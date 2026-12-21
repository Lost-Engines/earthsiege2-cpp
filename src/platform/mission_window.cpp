#include "mission_window.h"
#include <algorithm>
#include <format>
#include <iostream>
#include <utility>
#include "audio_output.h"
#include "input_codes.h"
#include "joystick.h"
#include "media/mission_audio.h"
#include "media/music.h"
#include "mission_alert.h"
#include "mission_preferences.h"
#include "render/cockpit_instruments.h"
#include "render/cockpit_messages.h"
#include "render/cockpit_motion.h"
#include "render/cockpit_renderer.h"
#include "render/gunsight.h"
#include "render/heads_down_display.h"
#include "render/mfd_display.h"
#include "render/mission_camera.h"
#include "render/mission_visuals.h"
#include "render/panel_lifecycle.h"
#include "render/squad_communications.h"
#include "resources/strings.h"
#include "simulation/demo_playback.h"
#include "simulation/device_input.h"
#include "simulation/fixed_math.h"
#include "simulation/mission_clock.h"
namespace earthsiege2 {
auto play_mission(window &display, resource_store const &resources, mission_script const &script,
                  std::span<squad_member const> squad, std::span<int16_t const, 1000> flags,
                  unsigned int frames, std::filesystem::path const &screenshot, audio_output *audio,
                  game_options options, std::filesystem::path const &preferences_file,
                  std::span<std::string const> mission_text, bool developer, int music_launch,
                  demo_playback *demo, mission_probe const *probe)->mission_window_result {
  bool recorded_input = demo || (probe && probe->input);
  auto write_preferences = demo ? std::filesystem::path{} : preferences_file;
  cockpit_motion motion;
  std::array<int, 2> recorded_pointer{};
  auto pointer_position{[&]{
    auto p = demo ? recorded_pointer : display.pointer_position();
    p[1] += motion.window_y;
    return p;
  }};
  scene_loader loader{resources};
  auto scene = loader.load(script, squad);
  scene_renderer renderer{resources, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{resources,
                        script,
                        scene,
                        rigs,
                        squad,
                        flags,
                        [&](size_t id){return renderer.replace_model(scene, id);}};
  auto player = world.player();
  auto &h{*world.combat().herc(player)};
  bool razor = world.aircraft().flies(player);
  joystick_device joystick{probe ? probe->joystick : joystick_source{}};
  joystick_input live_input;
  auto retained_bindings = options;
  bool connected = joystick.capabilities().present;
  bool restore_walking_bindings = !connected && options[12];
  auto initial_bytes = initialise_joystick_options(options, connected);
  if(!initial_bytes.empty()) {
    save_selected_options(write_preferences, options, initial_bytes);
  }
  keyjoy_settings keyjoy;
  auto keyjoy_file = preferences_file.parent_path() / "keyjoy.cfg";
  if(!std::filesystem::exists(keyjoy_file)) {
    keyjoy_file = resources.loose_file("data/keyjoy.cfg");
  }
  if(!keyjoy_file.empty()) {
    auto bytes = read_file(keyjoy_file);
    keyjoy = read_keyjoy(std::string_view{reinterpret_cast<char const *>(bytes.data()), bytes.size()});
  }
  auto configure_controller{[&](joystick_capabilities cap){
    world.pilot().throttle_mode =
        cap.present && cap.throttle && options[14] == 1 ? (world.pilot().throttle_mode < 0 ? -1 : 1) : 0;
    world.aircraft().settings(cap.present && cap.throttle && options[26] == 2);
  }};
  auto read_input{[&](bool camera, bool missile, bool keys_enabled = true){
    auto keys = display.keyboard().data();
    auto held = held_axis_keys(keys, razor, keys_enabled);
    auto cap = joystick.capabilities();
    if(cap.present && !connected) {
      if(restore_walking_bindings) {
        auto saved = load_options(preferences_file, retained_bindings);
        std::copy_n(saved.begin() + 13, 12, options.begin() + 13);
        restore_walking_bindings = false;
      }
      auto changed = initialise_joystick_options(options, true);
      if(!changed.empty()) {
        save_selected_options(write_preferences, options, changed);
      }
    }
    connected = cap.present;
    configure_controller(cap);
    if(demo) {
      return demo->poll(keyjoy.backturn, live_input.steering_latch(camera, missile));
    }
    return live_input.build(held, keys_enabled && keys[GLFW_KEY_SPACE] ? 1 : 0, joystick.poll(), cap,
                            options, {razor, camera, missile, keyjoy});
  }};
  mission_camera external_camera{scene, world};
  auto camera_font = read_font(resources.read("hfn/green6x8.hfn"));
  auto camera_strings = read_string_groups(resources.read("str/strings0.str"));
  std::vector<std::string> pilot_names;
  for(auto const &g : read_string_groups(resources.read("str/pilots.str"))) {
    for(auto const &n : g) {
      pilot_names.push_back(n.text);
    }
  }
  binary_reader camera_colours{resources.read("dat/colors.dat")};
  camera_colours.seek(38);
  int outside_colour = camera_colours.integer<int16_t>();
  cockpit_renderer cockpit{resources, h.profile().field(80)};
  cockpit_palette cockpit_colours{resources, scene.world, h.profile().field(80)};
  mission_visuals visuals{resources};
  cockpit_instruments instruments{resources};
  mfd_display mfd{resources, script, scene, squad, player};
  cockpit_messages messages{resources};
  random_state presentation_random;
  squad_communications radio{resources, scene, squad, player, script.header[4], &presentation_random};
  cockpit_panels panels{razor};
  int throttle_gauge{0};
  auto weapon_gauges = weapon_gauge_pictures(h, 0);
  struct target_picture {
    vec3<int32_t> point{};
    int radius{0};
    bool component{false};
  } saved_target;
  heads_down_display hdd{resources, script, scene, world, radio, cockpit.layout()};
  int cockpit_view{0};
  int view_command{-1};
  int view_cooldown{0};
  int view_destination{-1};
  auto queue_view{[&](int command){
    view_command = queue_cockpit_view(cockpit_view, view_command, command);
  }};
  std::vector<attributed_string> catalog_rows;
  for(auto const &group : read_string_groups(resources.read("str/sounds.str"))) {
    catalog_rows.insert(catalog_rows.end(), group.begin(), group.end());
  }
  auto sound_sink = probe && probe->audio ? probe->audio :
                    audio && audio->enabled() ? audio : nullptr;
  mission_audio sounds{catalog_rows, presentation_random, sound_sink, [&](std::string const &name)->audio_clip {
    if(resources.find(name)) {
      return load_game_sample(resources.read(name));
    }
    if(auto loose = resources.loose_file(name); !loose.empty()) {
      return load_game_sample(read_file(loose));
    }
    return {};
  }};
  sounds.camera(external_camera.attached_view());
  mission_clock clock{0};
  bool const live = !frames && !demo;
  auto presentation_time{[&]{
    return live ? clock.presentation(ticks()) : 1 + (uint32_t(world.elapsed()) >> 5);
  }};
  messages.computer.speak = [&](int clip){
    if(options[2]) {
      sounds.speak(std::format("simvoice/cvm_{:04}.wav", clip), presentation_time());
    }
  };
  messages.computer.tone = [&](int id){sounds.play(id);};
  radio.speak = [&](std::string const &name){
    if(options[2]) {
      sounds.speak(name, presentation_time());
    }
  };
  radio.tone = messages.computer.tone;
  radio.hiss_playing = [&]{return sounds.playing(28);};
  std::shared_ptr<music_stream> soundtrack;
  int track = mission_music_track(script.header[4], music_launch);
  if(track && audio && audio->enabled()) {
    for(auto extension : {"flac", "wav", "ogg", "mp3"}) {
      auto path = resources.loose_file(std::format("cd/track{:02}.{}", track, extension));
      if(path.empty()) {
        continue;
      }
      try {
        soundtrack = std::make_shared<music_stream>(path);
        soundtrack->enabled(options[0] != 0);
        audio->music(soundtrack);
      } catch(std::exception const &e) {
        std::cerr << "CD music: " << e.what() << '\n';
      }
      break;
    }
  }
  bool music_error_reported{false};
  bool power_announced = razor;
  int mfd_pressed{-1};
  int mfd_key{-1}, mfd_painted{-1};
  uint32_t mfd_deadline{};
  gunsight_renderer gunsight{resources};
  alert_art panel{resources};
  // The original cockpit buffer has 640 visible columns in a 1280-byte row.
  // Writes just beyond the view land in padding, not the next visible row.
  framebuffer frame{640, 480, 1280};
  framebuffer mfd_saved;
  framebuffer frame_without_caption;
  framebuffer backing_frame;
  bool backing_valid{false};
  int painted_view{-1};
  bool outside_transition_ready{false};
  cockpit.backdrop(frame);
  int mfd_saved_mode{-1};
  bool mfd_showing_radio{false};
  palette colours = renderer.colours();
  mission_window_result result;
  scene_view view;
  view.projection = cockpit.projection();
  view.bounds = cockpit.viewport();
  view.attached = external_camera.viewed();
  bool have_voice = std::ranges::any_of(resources.entries(program::simulator), [](auto const &entry){
    return entry.second.archive_name.starts_with("SIMVOICE") ||
           entry.second.archive_name.starts_with("simvoice");
  });
  if(!have_voice) {
    options[2] = options[3] = 0;
  }
  auto apply_preferences{[&]{
    radio.mode = options[2];
    messages.computer.mode = options[3];
    world.effects_detail = std::min<int>(options[11], 2);
    world.herc_detail = std::min<int>(options[9], 4);
    configure_controller(joystick.capabilities());
    view.detail = std::min<unsigned>(options[7], 2);
    view.terrain_textures = options[8] != 0;
    view.herc_detail = std::min<unsigned>(options[9], 4);
    view.structure_detail = std::min<unsigned>(options[10], 2);
    sounds.settings(options[0] != 0, options[1] != 0);
    if(soundtrack) {
      soundtrack->enabled(options[0] != 0);
    }
  }};
  apply_preferences();
  sounds.play(razor ? 45 : 19);
  if(razor) {
    sounds.pitch(45, 42000);
  }
  mfd.render_missile = [&](framebuffer &target, missile_camera_picture const &picture){
    scene_view camera;
    camera.detail = view.detail;
    camera.herc_detail = view.herc_detail;
    camera.structure_detail = view.structure_detail;
    camera.position = picture.position;
    camera.angles = picture.angles;
    camera.projection.perspective_shift = 7;
    camera.projection.near_distance = 128;
    camera.projection.centre = {(target.width() - 1) / 2, (target.height() - 1) / 2};
    camera.bounds = {0, 0, target.width() - 1, target.height() - 1};
    camera.sky = camera.terrain_textures = false;
    visuals.draw(target, renderer, scene, world, camera);
  };
  std::array<bool, 2> shield_presses{};
  // The widget pass paints the values latched by the preceding player update.
  // The scanner contacts and the power-on animation still run this frame.
  bool passive_button = !h.health.radar;
  auto shield_levels{[&]{
    auto const &v = h.health.shields;
    if(v.original <= 0) {
      return std::array<int, 2>{};
    }
    return std::array{v.front * 1024 / v.original, v.rear * 1024 / v.original};
  }};
  auto painted_shields = shield_levels();
  auto draw_content{[&](bool advance_radio){
    // Modal panels can redraw between ticks. Keep the current view until
    // ViewChain_Apply has consumed an external-camera transition.
    bool const external_transition = view_destination >= 0 && (view_destination == 4 || cockpit_view == 4);
    int active_view = view_destination >= 0 && (!external_transition || outside_transition_ready)
                         ? view_destination : cockpit_view;
    // Applying a pending view changes the widget gate before this frame's
    // target validation, even while the transition retains the previous view.
    world.cockpit_visible = active_view != 4;
    bool outside_entry = active_view == 4 && painted_view != 4;
    painted_view = active_view;
    // The original services weapon widgets before Player_PerFrameCockpitUpdate
    // exchanges their values. Keep that saved state across the world draw.
    auto painted_weapons = weapon_gauges;
    bool changed = active_view != motion.mode;
    if(changed && active_view < 4) {
      cockpit.backdrop(frame, active_view);
    }
    motion.change_view(active_view);
    motion.transitioning = view_destination >= 0;
    // Sim_RenderFrame captures the shake total before the per-frame cockpit
    // pass advances it. The new display origin moves the canopy this frame;
    // the world projection receives the previous total.
    int previous_shake = motion.total;
    auto coarse = presentation_time();
    motion.hit_tick(coarse, presentation_random);
    motion.step_tick(coarse);
    int projection_y = motion.window_y - previous_shake - motion.projection_kick;
    view.attached = external_camera.viewed();
    view.projection = cockpit.projection(active_view == 4 ? 0 : active_view);
    view.bounds = cockpit.viewport(active_view == 4 ? 0 : active_view);
    view.canvas_origin = cockpit.layout().views[active_view == 4 ? 0 : active_view].origin;
    view.projection.centre[1] += projection_y;
    // The native shake path subtracts the displacement from both right and
    // bottom. The display-origin translation cancels the bottom adjustment.
    view.bounds.right -= motion.total;
    view.bounds.top = std::max(view.bounds.top, motion.window_y);
    auto attached = external_camera.attached_view();
    view.position = attached.translation;
    view.angles = transform_angles(attached);
    // Positional requests inside Sim_MainTick use the preceding world draw's
    // camera. The map must not replace this listener as it does in the original.
    auto sound_eye = rotation_transform(view.angles);
    sound_eye.translation = view.position;
    sounds.camera(sound_eye);
    view.regions = active_view == 4 ? nullptr : &cockpit.regions(active_view);
    if(active_view != 4 && view.bounds.bottom > 0) {
      frame.mask(view.regions->polygons);
      visuals.draw(frame, renderer, scene, world, view);
      frame.mask({});
    } else if(active_view != 4) {
      frame.clear();
    }
    int throttle = razor ? world.aircraft().state(player).flight->state().throttle
                         : world.motion().walker(player)->state().throttle;
    // CockpitView_PerFrameUpdate paints the previous slider position before
    // Player_PerFrameCockpitUpdate copies the current throttle into the gauge.
    int painted_throttle = std::exchange(throttle_gauge, throttle);
    auto const &self{world.combat().unit(player)};
    int weapon_range = self.target < 0 ? 0 : combat_distance(self, world.combat().unit(self.target));
    weapon_gauges = weapon_gauge_pictures(h, weapon_range);
    std::array<weapon_panel_input, 10> row_values;
    for(size_t i{0}; i < h.weapons.size(); ++i) {
      auto const &w{h.weapons[i]};
      auto row = h.mounts[i].chain;
      if(!w.id || w.id == 27 || row >= row_values.size()) {
        continue;
      }
      row_values[row] = {w.id == 31 ? 1
                         : ammunition_weapon(w.id) ? 2
                         : equipment_pod(w.id) ? 3
                                                   : 0,
                         painted_weapons[row].charge};
    }
    int sensor = diagram_condition(h.health.components.internal_percent(h.table, 2));
    panels.update(coarse, active_view, view_destination >= 0, outside_entry, mfd.mode(), sensor, row_values,
                  painted_shields, uint16_t(self.heading),
                  presentation_random);
    // The HDD services portraits after impact and instrument updates. All
    // three consume the same presentation random stream (1.1 0x4327ea).
    if(advance_radio) {
      hdd.post_acknowledgement(coarse);
      radio.update(coarse, world.combat());
    }
    // Shield_BalanceInputRead runs in Player_PerFrameCockpitUpdate, after
    // simulation recharge. The gauge latches one press per facing; front wins
    // this frame if both are waiting, leaving rear for the following frame.
    for(int side{0}; side < 2; ++side) {
      if(!shield_presses[side]) {
        continue;
      }
      shield_presses[side] = false;
      h.health.shields.balance = std::clamp<int>(
          h.health.shields.balance + (side ? -102 : 102), 0, 1024);
      break;
    }
    hdd.sensor_state(panels.hdd_dark);
    if(active_view == 4) {
      auto const &camera{external_camera.current()};
      view.position = camera.position;
      view.angles = camera.angles;
      sound_eye = rotation_transform(view.angles);
      sound_eye.translation = view.position;
      sounds.camera(sound_eye);
      view.projection = {9, 256, 256, {320, 180}};
      view.bounds = {0, 0, 639, 389};
      view.attached.reset();
      if(outside_entry) {
        frame.clear(uint8_t(outside_colour));
      }
      visuals.draw(frame, renderer, scene, world, view);
      colours = cockpit_colours.colours(motion.impact);
      frame.clip({0, 0, 639, 479});
      frame.fill({0, 390, 639, 479}, uint8_t(outside_colour));
      // The first outside repaint clears the caption band after the view
      // chain has painted it. Its second scheduled caption survives.
      if(outside_entry) {
        return;
      }
      std::string name;
      auto actor = external_camera.caption_actor();
      if(actor == int(player)) {
        name = camera_strings.at(17).at(0).text;
      } else if(actor >= 0 && scene.actors[actor].roster >= 0 &&
              size_t(scene.actors[actor].roster) < squad.size()) {
        name = pilot_names.at(squad[scene.actors[actor].roster].pilot);
      }
      int top = std::min(389 + (479 - 389) / 2 - int(camera_font.height) / 2, 478 - int(camera_font.height));
      int bottom = top + int(camera_font.height);
      frame.text(camera_font, camera_strings.at(36).at(0).text + name, 100, bottom);
      frame.text(camera_font,
                 camera_strings.at(36).at(1).text +
                     camera_strings.at(36).at(external_camera.caption_controls_camera() ? 2 : 3).text,
                 430, bottom);
      return;
    }

    if((active_view == 0 || active_view == 3) && panels.shield_armed) {
      cockpit_colours.update(motion.impact, panels.shields, h.health.shields.balance, changed,
                             panels.shield_filling);
    } else if(changed && active_view == 2) {
      // SetView repaints every widget. Before startup finishes, the player's
      // end-of-frame update has reset the displayed shield values to zero.
      cockpit_colours.update(motion.impact, panels.shield_filling ? std::array<int, 2>{} : panels.shields,
                             h.health.shields.balance, true);
    }
    colours = cockpit_colours.colours(motion.impact);
    cockpit.paint(frame,
                  {int(h.power.pool) * 1024 / 10000, panels.shields[0], panels.shields[1], painted_throttle,
                   int16_t(panels.heading), world.pilot().turret().twist, panels.hud_dark},
                  active_view);
    if(active_view == 1) {
      hdd.draw(frame, presentation_time(),
               gunsight.marker.present ? std::optional{gunsight.marker.position} : std::nullopt);
      return;
    }
    if(active_view != 0) {
      return;
    }
    update_scanner(instruments.scanner, self, world.combat().ordered_units());
    instruments.scanner.passive_button = passive_button;
    int range = self.target < 0 ? 0 : combat_distance(self, world.combat().unit(self.target));
    instruments.console(frame, cockpit.layout(), h, world.combat().catalog, range, razor, panels.rows, painted_weapons);
    if(panels.mfd_ready) {
      mfd.synchronize(h.power.selected >= 0 && ammunition_kind(h.weapons.at(h.power.selected),
                                                               world.combat().catalog.projectiles) == 3);
    }
    auto &ordnance{world.ordnance()};
    mfd.missile.tracked = ordnance.missile().has_value();
    mfd.missile.live = ordnance.missile_live();
    mfd.missile.strike = ordnance.missile_strike;
    mfd.missile.locked = h.power.lamp;
    int missiles{0};
    for(auto const &w : h.weapons) {
      if(ammunition_kind(w, world.combat().catalog.projectiles) != 5) {
        missiles += w.rounds;
      }
    }
    mfd.missile.ammunition = missiles != 0;
    if(mfd.missile.live) {
      auto const &round{std::get<rocket_state>(ordnance.entry(*ordnance.missile()).state)};
      mfd.missile.position = round.position;
      mfd.missile.angles = round.angles;
    }
    mfd.target_component = world.target_component();
    auto mfd_area = cockpit.layout().rect(952);
    auto copy_panel{[&](framebuffer const &source, framebuffer &dest){
      for(int y = mfd_area.top; y <= mfd_area.bottom; ++y) {
        for(int x = mfd_area.left; x <= mfd_area.right; ++x) {
          dest.pixel(x, y, source.pixels()[size_t(y) * 640 + x]);
        }
      }
    }};
    // The MFD owns a clip region matching the scaled GAU panel. Its chrome
    // bitmap extends one pixel beyond the right and bottom of that region.
    auto mfd_clip = frame.clip();
    frame.clip({std::max(mfd_clip.left, mfd_area.left), std::max(mfd_clip.top, mfd_area.top),
                std::min(mfd_clip.right, mfd_area.right), std::min(mfd_clip.bottom, mfd_area.bottom)});
    // Keyboard activation repaints the button after the current panel pass.
    // A pointer press has its own lifetime, ending on release.
    int pressed = mfd_pressed >= 0 ? mfd_pressed : mfd_painted;
    if(coarse >= mfd_deadline || (mfd_key == 9 && mfd.mode() != 3) || (mfd_key == 7 && mfd.mode() != 4)) {
      mfd_key = -1;
    }
    mfd_painted = mfd_key;
    bool const transmission = !panels.mfd_blocked && radio.transmission().image && !mfd.holds_missile();
    // A radio picture redraws every tick. The scanner surround is installed
    // only on return to that page. During a shake its blit is clipped to the
    // translated display window, leaving the previous pixels above the clip.
    auto &offset = instruments.scanner.backdrop_offset;
    if(changed || mfd_saved_mode != mfd.mode() || panels.mfd_blocked || transmission) {
      offset = 0;
    } else if(mfd_showing_radio && mfd.mode() == 3) {
      offset = motion.window_y;
    }
    mfd_showing_radio = transmission;
    if(panels.mfd_blocked) {
      if(mfd_saved_mode == mfd.mode()) {
        copy_panel(mfd_saved, frame);
      } else if(mfd.mode() == 3) {
        instruments.draw_scanner(frame, cockpit.layout(), 0, pressed, 0);
      } else {
        instruments.draw_mfd_chrome(frame, cockpit.layout(), mfd.mode(), pressed);
      }
      instruments.draw_mfd_interruption(frame, cockpit.layout(), panels.scanner_frame, panels.mfd_wipe);
    } else if(transmission) {
      instruments.draw_mfd_chrome(frame, cockpit.layout(), mfd.mode(), pressed);
      auto clip = frame.clip();
      clip.left = mfd_area.left + 36;
      if(motion.window_y > 0 && mfd_saved_mode == mfd.mode()) {
        frame.clip(clip);
        copy_panel(mfd_saved, frame);
        clip.top += motion.window_y;
        frame.clip(clip);
      }
      radio.draw_transmission(frame, cockpit.layout());
    } else {
      if(offset > 0) {
        copy_panel(mfd_saved, frame);
      }
      mfd.draw(frame, cockpit.layout(), scene, world.combat(), instruments, world.pilot().turret().twist,
               presentation_time(), pressed, vec2<int32_t>{view.position[0], view.position[1]});
    }
    frame.clip(mfd_clip);
    copy_panel(frame, mfd_saved);
    mfd_saved_mode = mfd.mode();
    ordnance.missile_strike = mfd.missile.strike;
    if(!mfd.missile.tracked) {
      ordnance.release_camera();
    }
    hud_target_input target;
    target.selected = self.target >= 0;
    target.armed = target.selected;
    target.locked = h.power.lamp;
    target.component = saved_target.component;
    if(target.selected) {
      // Gunsight_SetValues copies the prior aim block to its children before
      // Gunsight_UpdateAndPaint reads the newly published target block.
      auto point = saved_target.point;
      for(size_t i{0}; i < 3; ++i) {
        target.world_delta[i] = wrap_long(int64_t(point[i]) - view.position[i]);
      }
      for(size_t i{0}; i < 2; ++i) {
        target.player_delta[i] = wrap_long(int64_t(point[i]) - scene.actors[player].position[i]);
      }
      // Raster_ModelToView uses the view's rebuilt angle matrix, like the
      // scene renderer, rather than the composed attachment matrix.
      auto target_camera = rotation_transform(view.angles);
      target_camera.translation = view.position;
      target.view_point = transform_point(point, inverse_transform(target_camera));
      target.radius = saved_target.radius;
      if(!panels.hud_dark) {
        saved_target = {world.target_point(), world.combat().model(self.target).root->header.radius,
                        world.target_component().has_value()};
      }
    }
    if(!panels.hud_dark) {
      cockpit.target(frame, target, 0, projection_y);
    }
    auto const &actor{scene.actors[player]};
    int speed;
    if(razor) {
      auto const &flight{*world.aircraft().state(player).flight};
      speed =
          display_speed(true, flight.state().body[1], h.profile().field(192), flight.parameters().max_speed);
    } else {
      auto const &walker{*world.motion().walker(player)};
      speed = display_speed(false, walker.state().speed, walker.controller().profile().field(192),
                            walker.controller().profile().field(4));
    }
    auto cursor = world.rules().group(actor.group).cursor;
    if(gunsight.marker.tick(actor.position)) {
      world.computer_message(0x1d);
    }
    if(!panels.hud_dark) {
      gunsight.draw(frame, cockpit.layout(),
                    {actor.position, world.rules().waypoint(actor.group, cursor + 1), self.heading, speed,
                     cursor, h.auto_track, presentation_time()});
      if(mfd.mode() != 3) {
        instruments.draw_repeater(frame, cockpit.layout(), world.pilot().turret().twist);
      }
      if(razor) {
        gunsight.altitude(frame, cockpit.layout(), actor.position[2],
                          scene.ground.height_at(actor.position[0], actor.position[1]),
                          scene.ground.highest_height());
      }
    }
    messages.draw(frame, cockpit.layout(), presentation_time(), motion.transitioning);
  }};
  auto draw{[&](bool advance_radio){
    // The original changes the display origin while retaining an unscrolled
    // backing surface. Clipped edge strips must retain those source pixels.
    if(backing_valid) {
      frame = backing_frame;
    }
    draw_content(advance_radio);
    backing_frame = frame;
    backing_valid = true;
    frame_without_caption = frame;
    radio.draw_caption(frame, cockpit.layout());
    if(motion.mode != 4) {
      cockpit.scroll(frame, motion.window_y, motion.mode);
      cockpit.scroll(frame_without_caption, motion.window_y, motion.mode);
    }
  }};
  int last_alert{-1};
  auto modal{[&](int status){
    last_alert = status;
    if(frames && !demo) {
      return -1;
    }
    draw(false);
    live_input.enter_modal();
    // AlertPanel_Enter adopts pointer focus while the old root still owns the
    // input queue. With a mouse installed this consumes one extra tape record.
    if(demo) {
      static_cast<void>(read_input(false, false));
    }
    auto text = status < 0 ? std::optional{mission_objective_lines(script, mission_text)}
                : status == 5 ? outstanding_objective_lines(script, mission_text, world.rules().outstanding())
                              : std::nullopt;
    int answer = show_mission_alert(
        display, panel, frame, colours, status, result.closed, text, [&]{return read_input(false, false);},
        [&](int i){live_input.latch(i);}, demo);
    return answer;
  }};
  auto preferences{[&]{
    live_input.enter_modal();
    if(demo) {
      static_cast<void>(read_input(false, false));
    }
    auto camera = external_camera.preferences_camera();
    show_mission_preferences(
        display, resources, options, write_preferences, razor, audio && audio->enabled(), have_voice,
        [&](framebuffer &target, palette &p){
          external_camera.preview_tick(camera);
          auto outside = view;
          outside.attached.reset();
          outside.position = camera.position;
          outside.angles = camera.angles;
          outside.bounds = {0, 0, 639, 299};
          outside.projection = {9, 256, 256, {320, 100}};
          target.clear(uint8_t(outside_colour));
          visuals.draw(target, renderer, scene, world, outside);
          p = renderer.colours();
        },
        apply_preferences, result.closed, joystick.capabilities(), [&]{return read_input(false, false);},
        [&](int i){live_input.latch(i);}, demo);
  }};
  world.show_alert = modal;
  display.title("Earthsiege 2 C++");
  unsigned rendered{0};
  framebuffer transition_source;
  bool stop{false};
  bool centre{false};
  auto choose_target{[&](bool nearest = false){world.choose_player_target(nearest);}};
  int pressed_widget{-1};
  constexpr int edge_widget = 300;
  auto hit_control{[&](std::array<int, 2> p){
    int command = cockpit_edge(cockpit_view, 2 * cockpit.layout().views[1].origin[1], p[0], p[1]);
    if(command >= 0) {
      return edge_widget + command;
    }
    if(cockpit_view == 4) {
      return -1;
    }
    if(cockpit_view == 1) {
      int widget = hdd.hit(p);
      return widget >= 0 ? widget + 200 : -1;
    }
    if(cockpit_view != 0) {
      return -1;
    }
    for(int row{0}; row < cockpit.layout().words[4]; ++row) {
      if(cockpit.layout().rect(20 + 16 * row).contains(p[0], p[1])) {
        return row;
      }
    }
    for(int i{0}; i < 3; ++i) {
      if(cockpit.layout().rect(484 + 16 * i).contains(p[0], p[1])) {
        return 32 + i;
      }
    }
    if(mfd.mode() == 1) {
      auto panel = cockpit.layout().rect(952);
      int row = flash_comm::hit(p[0] - panel.left - 36, p[1] - panel.top);
      if(row >= 0) {
        return 100 + row;
      }
    }
    int button = instruments.mfd_button(cockpit.layout(), p[0], p[1], mfd.mode());
    return button >= 0 ? 64 + button : -1;
  }};
  auto transmit{[&]{
    bool accepted = world.ai().broadcast_command(int16_t(mfd.comm.verb(mfd.comm.row)));
    mfd.comm.transmitted(accepted);
  }};
  auto select_row{[&](int row, bool chain = false){
    bool const was_enabled = h.ecm_enabled;
    h.select_row(row, chain);
    if(was_enabled != h.ecm_enabled) {
      messages.replace(42, 43, h.ecm_enabled ? 42 : 43, presentation_time());
    }
  }};
  auto click_control{[&](int widget, bool right, bool twice = false){
    if(widget >= edge_widget) {
      queue_view(widget - edge_widget);
      return;
    }
    if(widget >= 200) {
      // The map and order list accept only left clicks; the buttons accept either.
      if(right && widget >= 215) {
        return;
      }
      hdd.click(pointer_position(), twice);
      if(widget < 215) {
        sounds.play(17);
      }
      return;
    }
    if(widget >= 100) {
      int row = widget - 100;
      if(twice && row == mfd.comm.selected) {
        mfd.comm.row = row;
        transmit();
        sounds.play(17);
      } else {
        mfd.comm.selected = row;
      }
      return;
    }
    sounds.play(17);
    if(widget < 32) {
      select_row(widget, right);
      return;
    }
    if(widget == 32) {
      h.set_group((h.fire_group + 1) % 3);
    }
    if(widget == 33) {
      h.toggle_link();
    }
    if(widget == 34 && !razor) {
      h.auto_track = !h.auto_track;
      messages.replace(38, 39, h.auto_track ? 38 : 39, presentation_time());
      if(!h.auto_track) {
        centre = true;
      }
    }
    int button = widget - 64;
    if(button >= 0 && button < 6) {
      mfd.set_mode(button);
    }
    if(button == 7) {
      if(mfd.mode() == 4) {
        choose_target();
      }
      mfd.select();
    }
    if(button == 10 && !twice) {
      transmit();
    }
    if(button == 8) {
      instruments.scanner.range_index = (instruments.scanner.range_index + 1) % 3;
    }
    if(button == 9) {
      choose_target();
    }
    if(button == 11 || button == 12) {
      h.health.radar = button == 12;
      messages.replace(44, 45, h.health.radar ? 44 : 45, presentation_time());
      world.combat().refresh();
    }
  }};
  auto button_command{[&](int action){
    switch(action) {
    case 2:
      choose_target();
      break;
    case 3:
      if(!razor) {
        world.pilot().centre_body();
      }
      break;
    case 4:
      centre = true;
      break;
    case 5:
      if(joystick.capabilities().throttle && options[14] == 1) {
        world.pilot().throttle_mode = world.pilot().throttle_mode > 0 ? -1 : 1;
      }
      break;
    case 6:
      if(!razor) {
        h.auto_track = !h.auto_track;
        messages.replace(38, 39, h.auto_track ? 38 : 39, presentation_time());
        if(!h.auto_track) {
          centre = true;
        }
      }
      break;
    case 7:
      if(auto w = world.motion().walker(player)) {
        w->state().throttle = 0;
        w->state().throttle_dirty = true;
      }
      break;
    case 8:
      choose_target(true);
      break;
    case 9:
    case 10:
      shield_presses[action == 10 ? 0 : 1] = true;
      break;
    case 11:
    case 17:
      // The native HDD VIEW action tests the manager pointer, and can only leave.
      if(cockpit_view == 1) {
        queue_view(1);
      }
      break;
    case 12:
      if(auto command = external_camera.command(0x2f); command >= 0) {
        queue_view(command);
      }
      break;
    case 13:
      h.toggle_link();
      break;
    case 14:
      mfd.set_mode((mfd.mode() + 1) % 6);
      break;
    case 15:
      if(auto command = external_camera.request_chase(); command >= 0) {
        queue_view(command);
      }
      break;
    case 16:
      h.toggle_chain(0);
      break;
    case 18:
      h.set_group((h.fire_group + 1) % 3);
      break;
    case 19:
      h.select_next();
      break;
    case 20:
      h.select_next(-1);
      break;
    default:
      break;
    }
  }};
  std::array<int, 20> constexpr ending_button{1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1};
  auto dispatch_key{[&](int key, bool alt, bool ctrl){
    if(world.developer_command(input_command(key, alt, ctrl), developer, external_camera.viewed())) {
      return;
    }
    if((key == GLFW_KEY_F12 && !alt && !ctrl) || (key == GLFW_KEY_P && alt && !ctrl)) {
      preferences();
      return;
    }
    if(!alt && !ctrl && key == GLFW_KEY_V) {
      if(auto command = external_camera.command(0x2f); command >= 0) {
        queue_view(command);
      }
      return;
    }
    if(ctrl && !alt && (key == GLFW_KEY_F || key == GLFW_KEY_N || key == GLFW_KEY_P || key == GLFW_KEY_T)) {
      int code = key == GLFW_KEY_F ? 0x421 : key == GLFW_KEY_N ? 0x431 : key == GLFW_KEY_P ? 0x419 : 0x414;
      if(auto command = external_camera.command(code, developer); command >= 0) {
        queue_view(command);
      }
      return;
    }
    if(cockpit_view == 4) {
      if(key == GLFW_KEY_ESCAPE && !alt && !ctrl) {
        if(auto command = external_camera.command(1); command >= 0) {
          queue_view(command);
        }
        return;
      }
      if(!alt && !ctrl && (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_TAB)) {
        external_camera.toggle_control();
        return;
      }
      if(key == GLFW_KEY_N && !alt && !ctrl) {
        external_camera.next();
        return;
      }
      // The original hides the widget tree outside: these bindings do not
      // reach weapon rows, displays, scan controls or the targeting pod.
      if((key >= GLFW_KEY_F1 && key <= GLFW_KEY_F11) || (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) || key == GLFW_KEY_R ||
         key == GLFW_KEY_SEMICOLON || key == GLFW_KEY_D || key == GLFW_KEY_L || key == GLFW_KEY_GRAVE_ACCENT ||
         (alt && key != GLFW_KEY_W)) {
        return;
      }
    }
    if(key == GLFW_KEY_F11 && !alt && !ctrl) {
      modal(-1);
      return;
    }
    if(key >= GLFW_KEY_F1 && key <= GLFW_KEY_F6 && !alt && !ctrl) {
      mfd.set_mode(key - GLFW_KEY_F1);
      if(cockpit_view == 1) {
        queue_view(1);
      } else if(cockpit_view == 2 || cockpit_view == 3) {
        queue_view(6);
      }
      return;
    }
    if(!alt && !ctrl) {
      if(key == GLFW_KEY_F7 || key == GLFW_KEY_F8) {
        hdd.activate(key - GLFW_KEY_F7);
        queue_view(0);
        return;
      }
      if(key == GLFW_KEY_F9 || key == GLFW_KEY_F10) {
        queue_view(key == GLFW_KEY_F9 ? 5 : 4);
        return;
      }
      if(key == GLFW_KEY_ESCAPE) {
        queue_view(cockpit_view == 0 ? 0 : cockpit_view == 1 ? 1 : 6);
        return;
      }
      if(cockpit_view == 1) {
        int code{0};
        switch(key) {
        case GLFW_KEY_UP:
        case GLFW_KEY_KP_8:
          code = 0x48;
          break;
        case GLFW_KEY_DOWN:
        case GLFW_KEY_KP_2:
          code = 0x50;
          break;
        case GLFW_KEY_LEFT:
        case GLFW_KEY_KP_4:
          code = 0x4b;
          break;
        case GLFW_KEY_RIGHT:
        case GLFW_KEY_KP_6:
          code = 0x4d;
          break;
        case GLFW_KEY_MINUS:
        case GLFW_KEY_KP_SUBTRACT:
          code = 0xc;
          break;
        case GLFW_KEY_EQUAL:
        case GLFW_KEY_KP_ADD:
          code = 0xd;
          break;
        case GLFW_KEY_1:
          code = 2;
          break;
        case GLFW_KEY_2:
          code = 3;
          break;
        case GLFW_KEY_3:
          code = 4;
          break;
        case GLFW_KEY_S:
          code = 0x1f;
          break;
        case GLFW_KEY_I:
          code = 0x17;
          break;
        case GLFW_KEY_W:
          code = 0x11;
          break;
        case GLFW_KEY_D:
          code = 0x20;
          break;
        case GLFW_KEY_A:
          code = 0x1e;
          break;
        case GLFW_KEY_F:
          code = 0x21;
          break;
        case GLFW_KEY_T:
          code = 0x14;
          break;
        case GLFW_KEY_G:
          code = 0x22;
          break;
        case GLFW_KEY_O:
          code = 0x18;
          break;
        case GLFW_KEY_C:
          code = 0x2e;
          break;
        case GLFW_KEY_E:
          code = 0x12;
          break;
        case GLFW_KEY_COMMA:
          code = 0x33;
          break;
        case GLFW_KEY_PERIOD:
          code = 0x34;
          break;
        case GLFW_KEY_TAB:
          code = 0xf;
          break;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
          code = 0x1c;
          break;
        case GLFW_KEY_X:
          code = 0x2d;
          break;
        case GLFW_KEY_BACKSPACE:
          code = 0xe;
          break;
        case GLFW_KEY_KP_5:
          code = 0x4c;
          break;
        }
        if(code && hdd.key(code, pointer_position(), presentation_time())) {
          return;
        }
      }
    }
    if(!ctrl && cockpit_view != 1 && cockpit_view != 4) {
      int row{-1};
      switch(key) {
      case GLFW_KEY_A:
        row = 0;
        break;
      case GLFW_KEY_G:
        row = 1;
        break;
      case GLFW_KEY_H:
        row = 2;
        break;
      case GLFW_KEY_O:
        row = 3;
        break;
      case GLFW_KEY_C:
      case GLFW_KEY_E:
        row = 4;
        break;
      case GLFW_KEY_F:
        row = 5;
        break;
      }
      if(row >= 0 && (alt || mfd.mode() == 1)) {
        if(alt) {
          mfd.comm.row = row;
          int verb = mfd.comm.verb(row);
          if((key != GLFW_KEY_C || verb == 4) && (key != GLFW_KEY_E || verb == 7)) {
            transmit();
          }
        }
        if(mfd.mode() == 1) {
          mfd.comm.selected = row;
        }
        return;
      }
      if(!alt && mfd.mode() == 1 && (key == GLFW_KEY_COMMA || key == GLFW_KEY_PERIOD)) {
        mfd.comm.step(key == GLFW_KEY_COMMA ? -1 : 1);
        return;
      }
      if(!alt && mfd.mode() == 1 && key == GLFW_KEY_X) {
        transmit();
        return;
      }
      if(!alt && (mfd.mode() == 0 || mfd.mode() == 4) && key == GLFW_KEY_D) {
        click_control(71, false);
        return;
      }
    }
    if(key == GLFW_KEY_P && !alt && !ctrl) {
      modal(0);
      return;
    }
    if(key == GLFW_KEY_Q) {
      int status = ctrl ? 1 : world.rules().query();
      int answer = modal(status);
      if(status >= 0 && size_t(status) < ending_button.size() && answer == ending_button[status]) {
        result.status = status;
        result.ended = true;
        result.closed = ctrl;
      }
      return;
    }
    if(key >= GLFW_KEY_0 && key <= GLFW_KEY_9 && !ctrl && (cockpit_view != 1 || alt)) {
      int row = key == GLFW_KEY_0 ? 9 : int(key - GLFW_KEY_1);
      if(alt) {
        h.toggle_chain(row);
      } else {
        select_row(row);
      }
      return;
    }
    if(alt || ctrl) {
      if(alt && key == GLFW_KEY_D) {
        gunsight.marker.drop(scene.actors[player].position);
      }
      if(alt && key == GLFW_KEY_R) {
        instruments.scanner.range_index = (instruments.scanner.range_index + 1) % 3;
      }
      if(alt && key == GLFW_KEY_T) {
        choose_target();
      }
      if(alt && key == GLFW_KEY_W) {
        h.select_next(-1);
      }
      return;
    }
    if(key == GLFW_KEY_TAB && cockpit_view != 1) {
      world.cycle_target_component();
    }
    if(key == GLFW_KEY_KP_5) {
      stop = true;
    }
    if(key == GLFW_KEY_BACKSPACE) {
      centre = true;
    }
    if(key == GLFW_KEY_BACKSLASH && !razor) {
      h.auto_track = false;
      world.pilot().centre_body();
    }
    if(key == GLFW_KEY_W) {
      h.select_next();
    }
    if(key == GLFW_KEY_GRAVE_ACCENT) {
      h.set_group((h.fire_group + 1) % 3);
    }
    if(key == GLFW_KEY_L) {
      h.toggle_link();
    }
    if(key == GLFW_KEY_T && !razor) {
      h.auto_track = !h.auto_track;
      messages.replace(38, 39, h.auto_track ? 38 : 39, presentation_time());
      if(!h.auto_track) {
        centre = true;
      }
    }
    if(h.power.selected >= 0 && (key == GLFW_KEY_EQUAL || key == GLFW_KEY_MINUS ||
                                 (!razor && (key == GLFW_KEY_KP_ADD || key == GLFW_KEY_KP_SUBTRACT)))) {
      auto &w{h.weapons.at(h.power.selected)};
      adjust_weapon_power(w, (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD) ? 80 : -80);
    }
    if(!razor && (key == GLFW_KEY_LEFT_BRACKET || key == GLFW_KEY_RIGHT_BRACKET)) {
      shield_presses[key == GLFW_KEY_RIGHT_BRACKET ? 0 : 1] = true;
      sounds.play(17);
    }
    if(key == GLFW_KEY_R) {
      h.health.radar = !h.health.radar;
      sounds.play(h.health.radar ? 26 : 27);
      messages.replace(44, 45, h.health.radar ? 44 : 45, presentation_time());
      world.combat().refresh();
    }
    if(key == GLFW_KEY_SEMICOLON) {
      world.select_player_target(-1);
    }
    if(key == GLFW_KEY_ENTER || key == GLFW_KEY_APOSTROPHE) {
      if(key == GLFW_KEY_ENTER && cockpit_view == 0 && (mfd.mode() == 3 || mfd.mode() == 4)) {
        mfd_key = mfd.mode() == 3 ? 9 : 7;
        mfd_deadline = presentation_time() + 10;
      }
      choose_target(key == GLFW_KEY_APOSTROPHE);
    }
  }};
  device_input device;
  world.player_commands = [&]{
    if(auto action = live_input.action(device, options, razor)) {
      button_command(*action);
    }
  };
  auto dispatch_code{[&](uint16_t code){
    auto key = replay_key(code);
    if(key != GLFW_KEY_UNKNOWN) {
      dispatch_key(key, code & 0x200, code & 0x400);
    }
  }};
  if(demo) {
    world.timing.playback = true;
    demo->command = dispatch_code;
  }
  if(recorded_input) {
    world.primary_command = [&](pilot_controls &controls){
      dispatch_code(device.command);
      external_camera.input(controls, joystick.capabilities().throttle);
      controls.stop = std::exchange(stop, false);
      controls.centre = std::exchange(centre, false);
      return result.ended || result.closed || (demo && demo->stopped());
    };
  }
  demo_mouse_scope demo_mouse{demo, [&](recorded_mouse const &e){
    recorded_pointer = e.position;
    if(e.down & 1) {
      pressed_widget = hit_control(recorded_pointer);
      hdd.press(pressed_widget >= 200 && pressed_widget < edge_widget ? pressed_widget - 200 : -1);
      mfd_pressed =
                                      pressed_widget >= 64 && pressed_widget < 100 ? pressed_widget - 64 : -1;
    }
    if(e.up & 3) {
      int released = hit_control(recorded_pointer);
      bool right = e.up & 2;
      if(released >= 0 && (right || released == pressed_widget)) {
        click_control(released, right, e.twice);
      }
      pressed_widget = mfd_pressed = -1;
      hdd.press(-1);
    }
  }};
  if(probe && probe->tick) {
    probe->tick(scene, world, {}, false, last_alert);
  }
  clock = mission_clock{ticks()};
  demo_clock playback_clock;
  while(!result.closed && !result.ended && !(demo && demo->stopped())) {
    outside_transition_ready = false;
    if(soundtrack && !music_error_reported) {
      auto error = soundtrack->error();
      if(!error.empty()) {
        std::cerr << "CD music: " << error << '\n';
        music_error_reported = true;
      }
    }
    window_event event;
    while(display.poll(event)) {
      if(demo) {
        if(event.type == event_type::close || event.type == event_type::key_down) {
          demo->cancel();
        }
        // Live pointer events cannot change the recorded mission.
        continue;
      }
      if(event.type == event_type::close) {
        result.closed = true;
      }
      if(event.type == event_type::focus && event.focused == false) {
        pressed_widget = -1;
        mfd_pressed = -1;
        hdd.press(-1);
        sounds.suspend();
        if(soundtrack) {
          soundtrack->paused(true);
        }
        modal(0);
        sounds.resume();
        if(soundtrack) {
          soundtrack->paused(false);
        }
        continue;
      }
      if(event.type == event_type::button_down && event.button == GLFW_MOUSE_BUTTON_LEFT) {
        pressed_widget = hit_control(pointer_position());
        hdd.press(pressed_widget >= 200 && pressed_widget < edge_widget ? pressed_widget - 200 : -1);
        mfd_pressed = pressed_widget >= 64 && pressed_widget < 100 ? pressed_widget - 64 : -1;
      }
      if(event.type == event_type::button_up) {
        int released = hit_control(pointer_position());
        bool right = event.button == GLFW_MOUSE_BUTTON_RIGHT;
        if(released >= 0 && (right || (event.button == GLFW_MOUSE_BUTTON_LEFT && released == pressed_widget))) {
          click_control(released, right, event.clicks >= 2);
        }
        pressed_widget = -1;
        mfd_pressed = -1;
        hdd.press(-1);
      }
      if(event.type != event_type::key_down) {
        continue;
      }
      auto key = event.key;
      bool alt = event.modifiers & GLFW_MOD_ALT;
      bool ctrl = event.modifiers & GLFW_MOD_CONTROL;
      dispatch_key(key, alt, ctrl);
    }
    if(result.closed || result.ended || (demo && demo->stopped())) {
      break;
    }
    int16_t const step = live ? clock.advance(ticks()) : 81;
    if(!step) {
      // Poll for input again without advancing camera, panel or random state.
      sleep_ms(1);
      continue;
    }
    {
      device = probe && probe->input
                   ? probe->input(world.tick_count())
                   : read_input(external_camera.camera_control(), world.missile_driving(), cockpit_view != 1);
      if(demo && demo->stopped()) {
        break;
      }
      int16_t delta = demo ? device.delta : step;
      if(demo && demo->paced) {
        sleep_ms(playback_clock.wait_ms(ticks(), delta));
      }
      for(int i{0}; i < 4; ++i) {
        if(device.hat[i]) {
          queue_view(std::array{1, 0, 5, 4}[i]);
          break;
        }
      }
      pilot_controls controls{device.axes[0], device.axes[1], device.axes[2], device.axes[3], device.trigger};
      if(!recorded_input) {
        external_camera.input(controls, joystick.capabilities().throttle);
        controls.stop = std::exchange(stop, false);
        controls.centre = std::exchange(centre, false);
      }
      world.cockpit_visible = cockpit_view != 4;
      // Footstep/hit callbacks execute inside Sim_MainTick, before its elapsed
      // time is committed. Queuing them must retain that earlier timestamp.
      auto event_time = presentation_time();
      // Probe packets are captured after native device/latch filtering.
      if(probe && probe->input) {
        world.ordnance().trigger_latched = false;
      }
      if(world.step(controls, delta)) {
        result.ended = true;
        if(world.final_status >= 0) {
          result.status = world.final_status;
        }
      }
      // ViewChain_Apply follows player input in Sim_MainTick. Applying it
      // when the prior frame queues the transition redirects axes a tick early.
      if(view_destination >= 0 && (view_destination == 4 || cockpit_view == 4)) {
        external_camera.apply_transition();
        outside_transition_ready = true;
      }
      if(probe && probe->tick) {
        probe->tick(scene, world, device, result.ended, last_alert);
      }
      if(world.ordnance().trigger_latched) {
        live_input.latch(0);
      }
      if(h.health.destroyed && !world.timing.frozen && !external_camera.locked()) {
        external_camera.death(razor);
        cockpit_view = 4;
        view_destination = view_command = -1;
      }
      external_camera.tick(delta);
      if(probe && probe->camera) {
        probe->camera(world.tick_count(), external_camera.current());
      }
      auto coarse = presentation_time();
      motion.change_view(cockpit_view);
      motion.transitioning = view_destination >= 0;
      for(auto const &event : world.take_events()) {
        if(event.actor == int(player)) {
          if(event.kind == combat_event_kind::shake) {
            motion.hit(event_time, presentation_random);
          }
          if(event.kind == combat_event_kind::step_kick) {
            motion.step(event_time);
          }
        }
        if(probe && probe->sound) {
          probe->sound(world.tick_count(), event, sounds.listener_transform());
        }
        sounds.handle(event);
        messages.handle(event, event_time);
        // Order replies reach the queue during the cockpit pass, after the tick
        // clock advances (Win95 1.1 0x420acd -> 0x435d03 -> 0x434ed2).
        radio.handle(event, event.kind == combat_event_kind::squad_reply ? coarse : event_time);
      }
      if(!power_announced && coarse > 200) {
        auto readouts = h.health.components.readouts(h.table);
        bool damaged = std::any_of(readouts.begin() + 20, readouts.begin() + 30,
                                   [](int value){return diagram_condition(value) != 0;});
        messages.post(damaged ? 34 : 33, coarse);
        power_announced = true;
      }
      messages.computer.right = cockpit.layout().rect(1684).right;
      messages.computer.disabled = world.combat().unit(player).destroyed;
      messages.computer.external = cockpit_view == 4;
      messages.computer.update(coarse);
      radio.disabled = messages.computer.disabled;
      radio.heads_down = cockpit_view == 1;
      radio.transition = view_destination >= 0;
    }
    draw(true);
    if(outside_transition_ready && view_destination >= 0 && (view_destination == 4 || cockpit_view == 4)) {
      cockpit_view = view_destination;
      view_destination = view_command = -1;
      view_cooldown = 2;
    }
    if(view_destination >= 0 && view_destination < 4 && cockpit_view < 4) {
      auto origin = cockpit.layout().views[cockpit_view].origin;
      auto dest = cockpit.layout().views[view_destination].origin;
      int dx = (dest[0] - origin[0]) * 2;
      int dy = (dest[1] - origin[1]) * 2;
      int travel = std::abs(dx ? dx : dy);
      int step = dx ? 20 : 10;
      framebuffer slide;
      // Only message lifecycle updates are gated during the pending transition.
      // The slide redraws an existing caption at a fixed screen position.
      radio.transition = false;
      for(int moved = step; moved < travel + step; moved += step) {
        int ox = dx ? (dx > 0 ? moved : -moved) : 0;
        int oy = dy ? (dy > 0 ? moved : -moved) : 0;
        for(int y{0}; y < 480; ++y) {
          for(int x{0}; x < 640; ++x) {
            int sx = x + ox;
            int sy = y + oy;
            int tx = sx - dx;
            int ty = sy - dy;
            bool source = sx >= 0 && sx < 640 && sy >= 0 && sy < 480,
                 target = tx >= 0 && tx < 640 && ty >= 0 && ty < 480;
            slide.pixels()[size_t(y) * 640 + x] = target && (!source || view_destination == 0)
                                                      ? frame.pixels()[size_t(ty) * 640 + tx]
                                                  : source ? transition_source.pixels()[size_t(sy) * 640 + sx]
                                                           : 0;
          }
        }
        radio.draw_caption(slide, cockpit.layout());
        display.present(slide, colours);
      }
      cockpit_view = view_destination;
      view_destination = -1;
      view_command = -1;
      view_cooldown = 2;
      motion.finish_slide();
      radio.transition = false;
      radio.draw_caption(frame, cockpit.layout());
    }
    display.present(frame, colours);
    if(probe && probe->frame) {
      probe->frame(world.tick_count(), frame, colours);
    }
    if(probe && probe->presentation) {
      probe->presentation(world.tick_count(), presentation_random, panels);
    }
    passive_button = !h.health.radar;
    painted_shields = shield_levels();
    external_camera.frame_presented();
    if(view_cooldown) {
      --view_cooldown;
    } else if(view_command >= 0) {
      transition_source = frame_without_caption;
      if(view_command == 2) {
        view_destination = 4;
      } else if(view_command == 3) {
        view_destination = 0;
      } else if(view_command == 0) {
        view_destination = 1;
      } else if(view_command == 1) {
        view_destination = 0;
      } else if(view_command == 4) {
        view_destination = 2;
      } else if(view_command == 5) {
        view_destination = 3;
      } else {
        view_destination = 0;
      }
      // SetView repaints the returning HUD before the next simulation tick
      // on a horizontal slide (0x43d68b). Leaving the map skips this pass.
      if(view_destination == 0 && (cockpit_view == 2 || cockpit_view == 3) && !panels.hud_dark) {
        gunsight.clock.tick(presentation_time());
      }
    }
    if(frames && ++rendered >= frames) {
      break;
    }
  }
  if(audio) {
    audio->music({});
  }
  if(result.closed || result.ended) {
    result.results = world.results();
    result.flags = world.flags;
  }
  if(!screenshot.empty()) {
    frame.save(screenshot, colours);
  }
  std::cout << "Mission: " << world.tick_count() << " live ticks, " << scene.actors.size()
            << " actors, status " << result.status << '\n';
  result.options = options;
  if(demo) {
    result.demo_records = demo->position();
    demo->command = {};
    std::cout << "Demo: " << result.demo_records << " input records, " << world.elapsed() << " time units\n";
  }
  return result;
}
} // namespace earthsiege2
