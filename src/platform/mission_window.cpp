#include "mission_window.h"
#include "audio_output.h"
#include "joystick.h"
#include "mission_preferences.h"
#include "render/cockpit_instruments.h"
#include "render/cockpit_messages.h"
#include "render/cockpit_renderer.h"
#include "render/gunsight.h"
#include "render/heads_down_display.h"
#include "render/mfd_display.h"
#include "render/mission_camera.h"
#include "render/mission_visuals.h"
#include "render/panel_lifecycle.h"
#include "render/squad_communications.h"
#include "resources/strings.h"
#include "simulation/device_input.h"
#include "simulation/fixed_math.h"
#include <algorithm>
#include <format>
#include <iostream>
#include <utility>
namespace earthsiege2 {
namespace {
class status_panel {
  std::vector<bitmap> plates, buttons;
  font title_face, body_face, button_face, pressed_face;
  std::vector<std::vector<attributed_string>> strings;

public:
  explicit status_panel(resource_store const &r)
      : plates{read_bitmaps(r.read("hba/gnl_alrt.hba"))}, buttons{read_bitmaps(r.read("hba/alert.hba"))},
        title_face{read_font(r.read("hfn/title.hfn"))}, body_face{read_font(r.read("hfn/green6x8.hfn"))},
        button_face{read_font(r.read("hfn/active.hfn"))}, pressed_face{read_font(r.read("hfn/pushed.hfn"))},
        strings{read_string_groups(r.read("str/gnl_alrt.str"))} {}
  auto show(window &display, framebuffer const &background, palette const &colours, int status, bool &closed,
            std::function<device_input()> const &poll_input = {}, std::function<void(int)> const &latch = {})
      -> int {
    if(status < 0 || status >= 20)
      return -1;
    bool small = status < 2;
    int count = (status == 0 || status == 2 || status == 3 || status == 7 || status == 8 || status == 17 ||
                 status == 18)
                    ? 1
                    : 2;
    int width = small ? 178 : 444, height = small ? 68 : 218, x = (640 - width) / 2, y = (480 - height) / 2;
    auto caption = [&](size_t group, size_t index) -> std::string const & {
      return strings.at(group).at(index).text;
    };
    std::vector<std::string> body;
    if(!small)
      for(int i = 0; i < 4; ++i) {
        auto const &line = caption(2, status * 4 + i);
        if(line.empty())
          break;
        body.push_back(line);
      }
    std::vector<rectangle> rects;
    for(int i = 0; i < count; ++i) {
      int bx = small ? 28 : count == 1 ? 160 : i ? 240 : 82;
      int by = small ? (count == 1 ? 24 : i ? 42 : 16) : 160;
      rects.push_back({x + bx, y + by, x + bx + 122, y + by + 18});
    }
    auto hit = [&](int px, int py) {
      for(int i = 0; i < count; ++i)
        if(rects[i].contains(px, py))
          return i;
      return -1;
    };
    auto text = [&](framebuffer &frame, font const &face, std::string const &value, int left, int top,
                    int right) {
      frame.text(face, value, (left + right - face.text_width(value)) / 2, top + face.baseline);
    };
    int focus{}, down = -1, answer = -1;
    uint64_t close_at{};
    while(!closed) {
      SDL_Event event;
      while(display.poll(event)) {
        if(event.type == SDL_QUIT) {
          closed = true;
          return -1;
        }
        if(answer >= 0)
          continue;
        if(event.type == SDL_KEYDOWN && !event.key.repeat) {
          if(event.key.keysym.sym == SDLK_TAB)
            focus = (focus + 1) % count;
          if(event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)
            answer = focus;
          if(event.key.keysym.sym == SDLK_ESCAPE)
            answer = 0;
        }
        if(event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
          auto p = display.pointer_position();
          down = hit(p[0], p[1]);
          if(down >= 0)
            focus = down;
        }
        if(event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
          auto p = display.pointer_position();
          if(down >= 0 && down == hit(p[0], p[1]))
            answer = down;
          down = -1;
        }
      }
      if(poll_input && answer < 0) {
        auto device = poll_input();
        if(device.trigger) {
          answer = focus;
          latch(0);
        } else if(device.buttons[1]) {
          focus = (focus + 1) % count;
          latch(1);
        }
      }
      auto frame = background;
      frame.clip({0, 0, 639, 479});
      frame.image(plates.at(small ? 1 : 0), x, y);
      text(frame, title_face, caption(0, status), x, y, x + width);
      int row = body.size() == 1 ? 1 : 0;
      for(auto const &line : body) {
        text(frame, body_face, line, x + 100, y + 60 + 20 * row, x + 344);
        ++row;
      }
      for(int i = 0; i < count; ++i) {
        auto r = rects[i];
        bool pressed = answer == i || down == i;
        frame.image(buttons.at(pressed ? 1 : 0), r.left, r.top);
        text(frame, pressed ? pressed_face : button_face, caption(1, status * 2 + i), r.left, r.top, r.right);
      }
      display.present(frame, colours);
      if(answer >= 0) {
        if(!close_at)
          close_at = SDL_GetTicks64() + 96;
        if(SDL_GetTicks64() >= close_at)
          return answer;
      }
      SDL_Delay(8);
    }
    return -1;
  }
};
} // namespace
auto play_mission(window &display, resource_store const &resources, mission_script const &script,
                  std::span<squad_member const> squad, std::span<int16_t const, 1000> flags,
                  unsigned int frames, std::filesystem::path const &screenshot, audio_output *audio,
                  game_options options, std::filesystem::path const &preferences_file)
    -> mission_window_result {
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
                        [&](size_t id) {return renderer.replace_model(scene,id); }};
  world.settings(std::clamp<int>(script.header[7], 0, 3));
  auto player = world.player();
  auto &h = *world.combat().herc(player);
  bool razor = world.aircraft().flies(player);
  joystick_device joystick;
  joystick_input live_input;
  auto retained_bindings = options;
  bool connected = joystick.capabilities().present;
  bool restore_walking_bindings = !connected && options[12];
  auto initial_bytes = initialise_joystick_options(options, connected);
  if(!initial_bytes.empty())
    save_selected_options(preferences_file, options, initial_bytes);
  keyjoy_settings keyjoy;
  auto keyjoy_file = preferences_file.parent_path() / "keyjoy.cfg";
  if(!std::filesystem::exists(keyjoy_file))
    keyjoy_file = resources.loose_file("data/keyjoy.cfg");
  if(!keyjoy_file.empty()) {
    auto bytes = read_file(keyjoy_file);
    keyjoy = read_keyjoy(std::string_view{reinterpret_cast<char const *>(bytes.data()), bytes.size()});
  }
  auto configure_controller = [&](joystick_capabilities cap) {
    world.pilot().throttle_mode =
        cap.present && cap.throttle && options[14] == 1 ? (world.pilot().throttle_mode < 0 ? -1 : 1) : 0;
    world.aircraft().settings(cap.present && cap.throttle && options[26] == 2);
  };
  auto read_input = [&](bool camera, bool missile, bool keys_enabled = true) {
    auto keys = SDL_GetKeyboardState(nullptr);
    auto held = held_axis_keys(keys, razor, keys_enabled);
    auto cap = joystick.capabilities();
    if(cap.present && !connected) {
      if(restore_walking_bindings) {
        auto saved = load_options(preferences_file, retained_bindings);
        std::copy_n(saved.begin() + 13, 12, options.begin() + 13);
        restore_walking_bindings = false;
      }
      auto changed = initialise_joystick_options(options, true);
      if(!changed.empty())
        save_selected_options(preferences_file, options, changed);
    }
    connected = cap.present;
    configure_controller(cap);
    return live_input.build(held, keys_enabled && keys[SDL_SCANCODE_SPACE] ? 1 : 0, joystick.poll(), cap,
                            options, {razor, camera, missile, keyjoy});
  };
  mission_camera external_camera{scene, world};
  auto camera_font = read_font(resources.read("hfn/green6x8.hfn"));
  auto camera_strings = read_string_groups(resources.read("str/strings0.str"));
  std::vector<std::string> pilot_names;
  for(auto const &g : read_string_groups(resources.read("str/pilots.str")))
    for(auto const &n : g)
      pilot_names.push_back(n.text);
  binary_reader camera_colours{resources.read("dat/colors.dat")};
  camera_colours.seek(38);
  int outside_colour = camera_colours.integer<int16_t>();
  cockpit_renderer cockpit{resources, h.profile().field(80)};
  mission_visuals visuals{resources};
  cockpit_instruments instruments{resources};
  mfd_display mfd{resources, script, scene, squad, player};
  cockpit_messages messages{resources};
  random_state presentation_random;
  squad_communications radio{resources, scene, squad, player, script.header[4], &presentation_random};
  cockpit_panels panels{razor};
  heads_down_display hdd{resources, script, scene, world, radio, cockpit.layout()};
  int cockpit_view = 0, view_command = -1, view_cooldown = 0, view_destination = -1;
  auto queue_view = [&](int command) {
    view_command = queue_cockpit_view(cockpit_view, view_command, command);
  };
  std::map<std::string, audio_clip> samples;
  std::map<int, uint64_t> tone_voices;
  std::vector<uint64_t> speech_voices;
  std::vector<attributed_string> sound_catalog;
  for(auto const &group : read_string_groups(resources.read("str/sounds.str")))
    sound_catalog.insert(sound_catalog.end(), group.begin(), group.end());
  auto sample = [&](std::string const &name) -> audio_clip {
    auto at = samples.find(name);
    if(at != samples.end())
      return at->second;
    audio_clip clip;
    if(resources.find(name))
      clip = load_game_sample(resources.read(name));
    else if(auto loose = resources.loose_file(name); !loose.empty())
      clip = load_game_sample(read_file(loose));
    return samples.emplace(name, std::move(clip)).first->second;
  };
  messages.computer.speak = [&](int clip) {
    if(audio && options[2])
      speech_voices.push_back(audio->play(sample(std::format("simvoice/cvm_{:04}.wav", clip))));
  };
  messages.computer.tone = [&](int id) {
    if(!audio || id < 0 || size_t(id) >= sound_catalog.size())
      return;
    auto const &entry = sound_catalog[id];
    audio->stop(tone_voices[id]);
    tone_voices[id] = audio->play(sample("hmx/" + normalise_path(entry.text)), false,
                                  options[id < 10 ? 0 : 1] ? int(entry.attributes.at(1)) * 65000 / 65536 : 0);
  };
  radio.speak = [&](std::string const &name) {
    if(audio && options[2])
      speech_voices.push_back(audio->play(sample(name)));
  };
  radio.tone = messages.computer.tone;
  radio.hiss_playing = [&] { return audio && audio->playing(tone_voices[28]); };
  bool power_announced = razor;
  int mfd_pressed = -1;
  gunsight_renderer gunsight{resources};
  status_panel panel{resources};
  framebuffer frame, mfd_saved;
  int mfd_saved_mode = -1;
  palette colours = renderer.colours();
  mission_window_result result;
  scene_view view;
  view.projection = cockpit.projection();
  view.bounds = cockpit.viewport();
  view.attached = player;
  bool have_voice = std::ranges::any_of(resources.entries(program::simulator), [](auto const &entry) {
    return entry.second.archive_name.starts_with("SIMVOICE") ||
           entry.second.archive_name.starts_with("simvoice");
  });
  if(!have_voice)
    options[2] = options[3] = 0;
  auto apply_preferences = [&] {
    radio.mode = options[2];
    messages.computer.mode = options[3];
    world.effects_detail = std::min<int>(options[11], 2);
    world.herc_detail = std::min<int>(options[9], 4);
    configure_controller(joystick.capabilities());
    view.detail = std::min<unsigned>(options[7], 2);
    view.terrain_textures = options[8] != 0;
    view.herc_detail = std::min<unsigned>(options[9], 4);
    view.structure_detail = std::min<unsigned>(options[10], 2);
    if(audio)
      for(auto const &[id, voice] : tone_voices)
        audio->volume(
            voice, options[id < 10 ? 0 : 1] ? int(sound_catalog.at(id).attributes.at(1)) * 65000 / 65536 : 0);
  };
  apply_preferences();
  mfd.render_missile = [&](framebuffer &target, missile_camera_picture const &picture) {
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
  auto draw = [&] {
    int active_view = view_destination >= 0 ? view_destination : cockpit_view;
    view.attached = player;
    view.projection = cockpit.projection(active_view == 4 ? 0 : active_view);
    view.bounds = cockpit.viewport(active_view == 4 ? 0 : active_view);
    view.position = world.camera().translation;
    view.angles = transform_angles(world.camera());
    if(active_view != 4 && view.bounds.bottom > 0)
      visuals.draw(frame, renderer, scene, world, view);
    else
      frame.clear();
    int throttle = razor ? world.aircraft().state(player).flight->state().throttle
                         : world.motion().walker(player)->state().throttle;
    auto shield = [&](int charge) {
      return h.health.shields.original > 0 ? charge * 1024 / h.health.shields.original : 0;
    };
    auto const &self = world.combat().unit(player);
    std::array<weapon_panel_input, 10> row_values;
    for(size_t i = 0; i < h.weapons.size(); ++i) {
      auto const &w = h.weapons[i];
      auto row = h.mounts[i].chain;
      if(!w.id || w.id == 27 || row >= row_values.size())
        continue;
      row_values[row] = {w.id == 31                ? 1
                         : ammunition_weapon(w.id) ? 2
                         : equipment_pod(w.id)     ? 3
                                                   : 0,
                         w.id == 31 ? int(w.charge) : int(w.charge) * 1024 / 1200};
    }
    auto coarse = 1 + (uint32_t(world.elapsed()) >> 5);
    int sensor = diagram_condition(h.health.components.internal_percent(h.table, 2));
    panels.update(coarse, active_view, view_destination >= 0, mfd.mode(), sensor, row_values,
                  {shield(h.health.shields.front), shield(h.health.shields.rear)}, uint16_t(self.heading),
                  presentation_random);
    hdd.sensor_state(panels.hdd_dark);
    if(active_view == 4) {
      auto const &camera = external_camera.current();
      view.position = camera.position;
      view.angles = camera.angles;
      view.projection = {9, 256, 256, {320, 180}};
      view.bounds = {0, 0, 639, 389};
      view.attached.reset();
      frame.clear(uint8_t(outside_colour));
      visuals.draw(frame, renderer, scene, world, view);
      colours = renderer.colours();
      frame.clip({0, 0, 639, 479});
      frame.fill({0, 390, 639, 479}, uint8_t(outside_colour));
      std::string name;
      auto actor = external_camera.viewed();
      if(actor == player)
        name = camera_strings.at(17).at(0).text;
      else if(scene.actors[actor].roster >= 0 && size_t(scene.actors[actor].roster) < squad.size())
        name = pilot_names.at(squad[scene.actors[actor].roster].pilot);
      int top = std::min(389 + (479 - 389) / 2 - int(camera_font.height) / 2, 478 - int(camera_font.height));
      int bottom = top + int(camera_font.height);
      frame.text(camera_font, camera_strings.at(36).at(0).text + name, 100, bottom);
      frame.text(camera_font,
                 camera_strings.at(36).at(1).text +
                     camera_strings.at(36).at(external_camera.camera_control() ? 2 : 3).text,
                 430, bottom);
      return;
    }

    colours = cockpit.draw(frame, renderer.colours(),
                           {int(h.power.pool) * 1024 / 10000, panels.shields[0], panels.shields[1], throttle,
                            int16_t(panels.heading), world.pilot().turret().twist, panels.hud_dark},
                           active_view);
    if(active_view == 1) {
      hdd.draw(frame, uint32_t(world.elapsed()) >> 5,
               gunsight.marker.present ? std::optional{gunsight.marker.position} : std::nullopt);
      return;
    }
    if(active_view != 0)
      return;
    update_scanner(instruments.scanner, self, world.combat().ordered_units());
    int range = self.target < 0 ? 0 : combat_distance(self, world.combat().unit(self.target));
    instruments.console(frame, cockpit.layout(), h, world.combat().catalog, range, razor, panels.rows);
    if(panels.mfd_ready)
      mfd.synchronize(h.power.selected >= 0 && ammunition_kind(h.weapons.at(h.power.selected),
                                                               world.combat().catalog.projectiles) == 3);
    auto &ordnance = world.ordnance();
    mfd.missile.tracked = ordnance.missile().has_value();
    mfd.missile.live = ordnance.missile_live();
    mfd.missile.strike = ordnance.missile_strike;
    mfd.missile.locked = h.power.lamp;
    int missiles = 0;
    for(auto const &w : h.weapons)
      if(ammunition_kind(w, world.combat().catalog.projectiles) != 5)
        missiles += w.rounds;
    mfd.missile.ammunition = missiles != 0;
    if(mfd.missile.live) {
      auto const &round = std::get<rocket_state>(ordnance.entry(*ordnance.missile()).state);
      mfd.missile.position = round.position;
      mfd.missile.angles = round.angles;
    }
    mfd.target_component = world.target_component();
    auto mfd_area = cockpit.layout().rect(952);
    auto copy_panel = [&](framebuffer const &source, framebuffer &dest) {
      for(int y = mfd_area.top; y <= mfd_area.bottom; ++y)
        for(int x = mfd_area.left; x <= mfd_area.right; ++x)
          dest.pixel(x, y, source.pixels()[size_t(y) * 640 + x]);
    };
    if(panels.mfd_blocked) {
      if(mfd_saved_mode == mfd.mode())
        copy_panel(mfd_saved, frame);
      else if(mfd.mode() == 3)
        instruments.draw_scanner(frame, cockpit.layout(), 0, mfd_pressed, 0);
      else
        instruments.draw_mfd_chrome(frame, cockpit.layout(), mfd.mode(), mfd_pressed);
      instruments.draw_mfd_interruption(frame, cockpit.layout(), panels.scanner_frame, panels.mfd_wipe);
    } else if(radio.transmission().image && !mfd.holds_missile()) {
      instruments.draw_mfd_chrome(frame, cockpit.layout(), mfd.mode(), mfd_pressed);
      radio.draw_transmission(frame, cockpit.layout());
    } else
      mfd.draw(frame, cockpit.layout(), scene, world.combat(), instruments, world.pilot().turret().twist,
               uint32_t(world.elapsed()) >> 5, mfd_pressed);
    copy_panel(frame, mfd_saved);
    mfd_saved_mode = mfd.mode();
    ordnance.missile_strike = mfd.missile.strike;
    if(!mfd.missile.tracked)
      ordnance.release_camera();
    hud_target_input target;
    target.selected = self.target >= 0;
    target.armed = target.selected;
    target.locked = h.power.lamp;
    target.component = world.target_component().has_value();
    if(target.selected) {
      auto point = world.target_point();
      for(size_t i = 0; i < 3; ++i)
        target.world_delta[i] = wrap_long(int64_t(point[i]) - view.position[i]);
      for(size_t i = 0; i < 2; ++i)
        target.player_delta[i] = wrap_long(int64_t(point[i]) - scene.actors[player].position[i]);
      target.view_point = transform_point(point, inverse_transform(world.camera()));
      target.radius = world.combat().model(self.target).root->header.radius;
    }
    if(!panels.hud_dark)
      cockpit.target(frame, target);
    auto const &actor = scene.actors[player];
    int speed;
    if(razor) {
      auto const &flight = *world.aircraft().state(player).flight;
      speed =
          display_speed(true, flight.state().body[1], h.profile().field(192), flight.parameters().max_speed);
    } else {
      auto const &walker = *world.motion().walker(player);
      speed = display_speed(false, walker.state().speed, walker.controller().profile().field(192),
                            walker.controller().profile().field(4));
    }
    auto cursor = world.rules().group(actor.group).cursor;
    if(gunsight.marker.tick(actor.position))
      world.computer_message(0x1d);
    if(!panels.hud_dark)
      gunsight.draw(frame, cockpit.layout(),
                    {actor.position, world.rules().waypoint(actor.group, cursor + 1), self.heading, speed,
                     cursor, h.auto_track, uint32_t(world.elapsed()) >> 5});
    messages.draw(frame, cockpit.layout(), uint32_t(world.elapsed()) >> 5);
    radio.draw_caption(frame, cockpit.layout());
  };
  uint64_t previous = SDL_GetTicks64();
  double accumulator{};
  auto modal = [&](int status) {
    if(frames)
      return -1;
    draw();
    live_input.enter_modal();
    int answer = panel.show(
        display, frame, colours, status, result.closed, [&] { return read_input(false, false); },
        [&](int i) { live_input.latch(i); });
    previous = SDL_GetTicks64();
    accumulator = 0;
    return answer;
  };
  auto preferences = [&] {
    live_input.enter_modal();
    auto camera = external_camera.preferences_camera();
    show_mission_preferences(
        display, resources, options, preferences_file, razor, audio && audio->enabled(), have_voice,
        [&](framebuffer &target, palette &p) {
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
        apply_preferences, result.closed, joystick.capabilities(), [&] { return read_input(false, false); },
        [&](int i) { live_input.latch(i); });
    previous = SDL_GetTicks64();
    accumulator = 0;
  };
  world.show_alert = modal;
  display.title("Earthsiege 2 C++");
  unsigned rendered{};
  framebuffer transition_source;
  bool stop{}, centre{};
  int shortlist_head = -1;
  auto choose_target = [&](bool nearest = false) {
    std::vector<combatant> objects;
    for(auto const &u : world.combat().ordered_units())
      if(!u.waiting)
        objects.push_back(u);
    auto const &self = world.combat().unit(player);
    int target;
    if(nearest)
      target = nearest_player_target(objects, self);
    else {
      auto list = player_shortlist(objects, self);
      target = cycle_target(list, shortlist_head, self.target);
      shortlist_head = list.empty() ? -1 : list[0];
    }
    world.combat().select_target(player, target);
  };
  int pressed_widget = -1;
  auto hit_control = [&](std::array<int, 2> p) {
    if(cockpit_view == 4)
      return -1;
    if(cockpit_view == 1) {
      int widget = hdd.hit(p);
      return widget >= 0 ? widget + 200 : -1;
    }
    if(cockpit_view != 0)
      return -1;
    for(int row = 0; row < cockpit.layout().words[4]; ++row)
      if(cockpit.layout().rect(20 + 16 * row).contains(p[0], p[1]))
        return row;
    for(int i = 0; i < 3; ++i)
      if(cockpit.layout().rect(484 + 16 * i).contains(p[0], p[1]))
        return 32 + i;
    if(mfd.mode() == 1) {
      auto panel = cockpit.layout().rect(952);
      int row = flash_comm::hit(p[0] - panel.left - 36, p[1] - panel.top);
      if(row >= 0)
        return 100 + row;
    }
    int button = instruments.mfd_button(cockpit.layout(), p[0], p[1], mfd.mode());
    return button >= 0 ? 64 + button : -1;
  };
  auto transmit = [&] {
    bool accepted = world.ai().broadcast_command(int16_t(mfd.comm.verb(mfd.comm.row)));
    mfd.comm.transmitted(accepted);
  };
  auto click_control = [&](int widget, bool right, bool twice = false) {
    if(widget >= 200) {
      // The map and order list accept only left clicks; the buttons accept either.
      if(right && widget >= 215)
        return;
      hdd.click(display.pointer_position(), twice);
      return;
    }
    if(widget >= 100) {
      int row = widget - 100;
      if(twice && row == mfd.comm.selected) {
        mfd.comm.row = row;
        transmit();
      } else
        mfd.comm.selected = row;
      return;
    }
    if(widget < 32) {
      h.select_row(widget, right);
      return;
    }
    if(widget == 32)
      h.set_group((h.fire_group + 1) % 3);
    if(widget == 33)
      h.toggle_link();
    if(widget == 34 && !razor) {
      h.auto_track = !h.auto_track;
      messages.replace(38, 39, h.auto_track ? 38 : 39, uint32_t(world.elapsed()) >> 5);
      if(!h.auto_track)
        centre = true;
    }
    int button = widget - 64;
    if(button >= 0 && button < 6)
      mfd.set_mode(button);
    if(button == 7) {
      if(mfd.mode() == 4)
        choose_target();
      mfd.select();
    }
    if(button == 10 && !twice)
      transmit();
    if(button == 8)
      instruments.scanner.range_index = (instruments.scanner.range_index + 1) % 3;
    if(button == 9)
      choose_target();
    if(button == 11 || button == 12) {
      h.health.radar = button == 12;
      messages.replace(44, 45, h.health.radar ? 44 : 45, uint32_t(world.elapsed()) >> 5);
      world.combat().refresh();
    }
  };
  auto button_command = [&](int action) {
    switch(action) {
    case 2:
      choose_target();
      break;
    case 3:
      if(!razor)
        world.pilot().centre_body();
      break;
    case 4:
      centre = true;
      break;
    case 5:
      if(joystick.capabilities().throttle && options[14] == 1)
        world.pilot().throttle_mode = world.pilot().throttle_mode > 0 ? -1 : 1;
      break;
    case 6:
      if(!razor) {
        h.auto_track = !h.auto_track;
        messages.replace(38, 39, h.auto_track ? 38 : 39, uint32_t(world.elapsed()) >> 5);
        if(!h.auto_track)
          centre = true;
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
      h.health.shields.balance =
          std::clamp<int>(h.health.shields.balance + (action == 10 ? 102 : -102), 0, 1024);
      break;
    case 11:
    case 17:
      // The native HDD VIEW action tests the manager pointer, and can only leave.
      if(cockpit_view == 1)
        queue_view(1);
      break;
    case 12:
      if(!external_camera.locked())
        queue_view(cockpit_view == 4 ? 3 : 2);
      break;
    case 13:
      h.toggle_link();
      break;
    case 14:
      mfd.set_mode((mfd.mode() + 1) % 6);
      break;
    case 15:
      external_camera.chase();
      if(external_camera.mode() == 4 || external_camera.mode() == 2) {
        cockpit_view = external_camera.external() ? 4 : 0;
        view_destination = view_command = -1;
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
  };
  device_input device;
  world.player_commands = [&] {
    if(auto action = live_input.action(device, options, razor))
      button_command(*action);
  };
  constexpr std::array<int, 20> ending_button{1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1};
  while(!result.closed && !result.ended) {
    SDL_Event event;
    while(display.poll(event)) {
      if(event.type == SDL_QUIT)
        result.closed = true;
      if(event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        pressed_widget = -1;
        mfd_pressed = -1;
        hdd.press(-1);
        modal(0);
        continue;
      }
      if(event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        pressed_widget = hit_control(display.pointer_position());
        hdd.press(pressed_widget >= 200 ? pressed_widget - 200 : -1);
        mfd_pressed = pressed_widget >= 64 && pressed_widget < 100 ? pressed_widget - 64 : -1;
      }
      if(event.type == SDL_MOUSEBUTTONUP) {
        int released = hit_control(display.pointer_position());
        bool right = event.button.button == SDL_BUTTON_RIGHT;
        if(released >= 0 && (right || (event.button.button == SDL_BUTTON_LEFT && released == pressed_widget)))
          click_control(released, right, event.button.clicks >= 2);
        pressed_widget = -1;
        mfd_pressed = -1;
        hdd.press(-1);
      }
      if(event.type != SDL_KEYDOWN)
        continue;
      auto key = event.key.keysym.sym;
      bool alt = event.key.keysym.mod & KMOD_ALT, ctrl = event.key.keysym.mod & KMOD_CTRL;
      if((key == SDLK_F12 && !alt && !ctrl) || (key == SDLK_p && alt && !ctrl)) {
        preferences();
        continue;
      }
      if(!alt && !ctrl && key == SDLK_v) {
        if(!external_camera.locked())
          queue_view(cockpit_view == 4 ? 3 : 2);
        continue;
      }
      if(cockpit_view == 4) {
        if(key == SDLK_ESCAPE && !alt && !ctrl) {
          if(!external_camera.locked())
            queue_view(3);
          continue;
        }
        if(!alt && !ctrl && (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_TAB)) {
          external_camera.toggle_control();
          continue;
        }
        if(key == SDLK_n && !alt && !ctrl) {
          external_camera.next();
          continue;
        }
        if(key == SDLK_f && ctrl && !alt) {
          external_camera.free();
          continue;
        }
        // The original hides the widget tree outside: these bindings do not
        // reach weapon rows, displays, scan controls or the targeting pod.
        if((key >= SDLK_F1 && key <= SDLK_F11) || (key >= SDLK_0 && key <= SDLK_9) || key == SDLK_r ||
           key == SDLK_SEMICOLON || key == SDLK_d || key == SDLK_l || key == SDLK_BACKQUOTE ||
           (alt && key != SDLK_w))
          continue;
      }
      if(key >= SDLK_F1 && key <= SDLK_F6 && !alt && !ctrl) {
        mfd.set_mode(key - SDLK_F1);
        if(cockpit_view == 1)
          queue_view(1);
        else if(cockpit_view == 2 || cockpit_view == 3)
          queue_view(6);
        continue;
      }
      if(!alt && !ctrl) {
        if(key == SDLK_F7 || key == SDLK_F8) {
          hdd.activate(key - SDLK_F7);
          queue_view(0);
          continue;
        }
        if(key == SDLK_F9 || key == SDLK_F10) {
          queue_view(key == SDLK_F9 ? 5 : 4);
          continue;
        }
        if(key == SDLK_ESCAPE) {
          queue_view(cockpit_view == 0 ? 0 : cockpit_view == 1 ? 1 : 6);
          continue;
        }
        if(cockpit_view == 1) {
          int code = 0;
          switch(key) {
          case SDLK_UP:
          case SDLK_KP_8:
            code = 0x48;
            break;
          case SDLK_DOWN:
          case SDLK_KP_2:
            code = 0x50;
            break;
          case SDLK_LEFT:
          case SDLK_KP_4:
            code = 0x4b;
            break;
          case SDLK_RIGHT:
          case SDLK_KP_6:
            code = 0x4d;
            break;
          case SDLK_MINUS:
          case SDLK_KP_MINUS:
            code = 0xc;
            break;
          case SDLK_EQUALS:
          case SDLK_KP_PLUS:
            code = 0xd;
            break;
          case SDLK_1:
            code = 2;
            break;
          case SDLK_2:
            code = 3;
            break;
          case SDLK_3:
            code = 4;
            break;
          case SDLK_s:
            code = 0x1f;
            break;
          case SDLK_i:
            code = 0x17;
            break;
          case SDLK_w:
            code = 0x11;
            break;
          case SDLK_d:
            code = 0x20;
            break;
          case SDLK_a:
            code = 0x1e;
            break;
          case SDLK_f:
            code = 0x21;
            break;
          case SDLK_t:
            code = 0x14;
            break;
          case SDLK_g:
            code = 0x22;
            break;
          case SDLK_o:
            code = 0x18;
            break;
          case SDLK_c:
            code = 0x2e;
            break;
          case SDLK_e:
            code = 0x12;
            break;
          case SDLK_COMMA:
            code = 0x33;
            break;
          case SDLK_PERIOD:
            code = 0x34;
            break;
          case SDLK_TAB:
            code = 0xf;
            break;
          case SDLK_RETURN:
          case SDLK_KP_ENTER:
            code = 0x1c;
            break;
          case SDLK_x:
            code = 0x2d;
            break;
          case SDLK_BACKSPACE:
            code = 0xe;
            break;
          case SDLK_KP_5:
            code = 0x4c;
            break;
          }
          if(code && hdd.key(code, display.pointer_position()))
            continue;
        }
      }
      if(!ctrl && cockpit_view != 1 && cockpit_view != 4) {
        int row = -1;
        switch(key) {
        case SDLK_a:
          row = 0;
          break;
        case SDLK_g:
          row = 1;
          break;
        case SDLK_h:
          row = 2;
          break;
        case SDLK_o:
          row = 3;
          break;
        case SDLK_c:
        case SDLK_e:
          row = 4;
          break;
        case SDLK_f:
          row = 5;
          break;
        }
        if(row >= 0 && (alt || mfd.mode() == 1)) {
          if(alt) {
            mfd.comm.row = row;
            int verb = mfd.comm.verb(row);
            if((key != SDLK_c || verb == 4) && (key != SDLK_e || verb == 7))
              transmit();
          }
          if(mfd.mode() == 1)
            mfd.comm.selected = row;
          continue;
        }
        if(!alt && mfd.mode() == 1 && (key == SDLK_COMMA || key == SDLK_PERIOD)) {
          mfd.comm.step(key == SDLK_COMMA ? -1 : 1);
          continue;
        }
        if(!alt && mfd.mode() == 1 && key == SDLK_x) {
          transmit();
          continue;
        }
        if(!alt && (mfd.mode() == 0 || mfd.mode() == 4) && key == SDLK_d) {
          click_control(71, false);
          continue;
        }
      }
      if(key == SDLK_p && !alt && !ctrl) {
        modal(0);
        continue;
      }
      if(key == SDLK_q) {
        int status = ctrl ? 1 : world.rules().query();
        int answer = modal(status);
        if(status >= 0 && size_t(status) < ending_button.size() && answer == ending_button[status]) {
          result.status = status;
          result.ended = true;
          result.closed = ctrl;
        }
        continue;
      }
      if(key >= SDLK_0 && key <= SDLK_9 && !ctrl && (cockpit_view != 1 || alt)) {
        int row = key == SDLK_0 ? 9 : int(key - SDLK_1);
        if(alt)
          h.toggle_chain(row);
        else
          h.select_row(row);
        continue;
      }
      if(alt || ctrl) {
        if(alt && key == SDLK_d)
          gunsight.marker.drop(scene.actors[player].position);
        if(alt && key == SDLK_r)
          instruments.scanner.range_index = (instruments.scanner.range_index + 1) % 3;
        if(alt && key == SDLK_t)
          choose_target();
        if(alt && key == SDLK_w)
          h.select_next(-1);
        continue;
      }
      if(key == SDLK_TAB && cockpit_view != 1)
        world.cycle_target_component();
      if(key == SDLK_KP_5)
        stop = true;
      if(key == SDLK_BACKSPACE)
        centre = true;
      if(key == SDLK_BACKSLASH && !razor) {
        h.auto_track = false;
        world.pilot().centre_body();
      }
      if(key == SDLK_w)
        h.select_next();
      if(key == SDLK_BACKQUOTE)
        h.set_group((h.fire_group + 1) % 3);
      if(key == SDLK_l)
        h.toggle_link();
      if(key == SDLK_t && !razor) {
        h.auto_track = !h.auto_track;
        messages.replace(38, 39, h.auto_track ? 38 : 39, uint32_t(world.elapsed()) >> 5);
        if(!h.auto_track)
          centre = true;
      }
      if(h.power.selected >= 0 && (key == SDLK_EQUALS || key == SDLK_MINUS ||
                                   (!razor && (key == SDLK_KP_PLUS || key == SDLK_KP_MINUS)))) {
        auto &w = h.weapons.at(h.power.selected);
        if(!ammunition_weapon(w.id) && !equipment_pod(w.id))
          w.target =
              std::clamp<int>(w.target + ((key == SDLK_EQUALS || key == SDLK_KP_PLUS) ? 80 : -80), 0, 1200);
      }
      if(key == SDLK_LEFTBRACKET || key == SDLK_RIGHTBRACKET)
        h.health.shields.balance =
            std::clamp<int>(h.health.shields.balance + (key == SDLK_RIGHTBRACKET ? 102 : -102), 0, 1024);
      if(key == SDLK_r) {
        h.health.radar = !h.health.radar;
        messages.replace(44, 45, h.health.radar ? 44 : 45, uint32_t(world.elapsed()) >> 5);
        world.combat().refresh();
      }
      if(key == SDLK_SEMICOLON)
        world.combat().select_target(player, -1);
      if(key == SDLK_RETURN || key == SDLK_QUOTE)
        choose_target(key == SDLK_QUOTE);
    }
    auto now = SDL_GetTicks64();
    accumulator = std::min(accumulator + double(now - previous), 250.0);
    previous = now;
    if(frames)
      accumulator = 40;
    while(accumulator >= 40 && !result.closed && !result.ended) {
      device = read_input(external_camera.camera_control(), world.missile_driving(), cockpit_view != 1);
      for(int i = 0; i < 4; ++i)
        if(device.hat[i]) {
          queue_view(std::array{1, 0, 5, 4}[i]);
          break;
        }
      pilot_controls controls{device.axes[0], device.axes[1], device.axes[2], device.axes[3], device.trigger};
      external_camera.input(controls, joystick.capabilities().throttle);
      controls.stop = std::exchange(stop, false);
      controls.centre = std::exchange(centre, false);
      accumulator -= 40;
      if(world.step(controls)) {
        result.ended = true;
        result.status = world.final_status;
      }
      if(world.ordnance().trigger_latched)
        live_input.latch(0);
      if(h.health.destroyed && !world.timing.frozen && !external_camera.locked()) {
        external_camera.death(razor);
        cockpit_view = 4;
        view_destination = view_command = -1;
      }
      external_camera.tick(81);
      auto coarse = uint32_t(world.elapsed()) >> 5;
      for(auto const &event : world.take_events()) {
        messages.handle(event, coarse);
        radio.handle(event, coarse);
      }
      if(!power_announced && coarse > 200) {
        auto readouts = h.health.components.readouts(h.table);
        bool damaged = std::any_of(readouts.begin() + 20, readouts.begin() + 30,
                                   [](int value) { return diagram_condition(value) != 0; });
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
      radio.update(coarse, world.combat());
    }
    draw();
    if(view_destination >= 0 && (view_destination == 4 || cockpit_view == 4)) {
      cockpit_view = view_destination;
      view_destination = view_command = -1;
      view_cooldown = 2;
    }
    if(view_destination >= 0) {
      auto origin = cockpit.layout().views[cockpit_view].origin;
      auto dest = cockpit.layout().views[view_destination].origin;
      int dx = (dest[0] - origin[0]) * 2, dy = (dest[1] - origin[1]) * 2;
      int travel = std::abs(dx ? dx : dy), step = dx ? 20 : 10;
      framebuffer slide;
      for(int moved = step; moved < travel + step; moved += step) {
        int ox = dx ? (dx > 0 ? moved : -moved) : 0, oy = dy ? (dy > 0 ? moved : -moved) : 0;
        for(int y = 0; y < 480; ++y)
          for(int x = 0; x < 640; ++x) {
            int sx = x + ox, sy = y + oy, tx = sx - dx, ty = sy - dy;
            bool source = sx >= 0 && sx < 640 && sy >= 0 && sy < 480,
                 target = tx >= 0 && tx < 640 && ty >= 0 && ty < 480;
            slide.pixels()[size_t(y) * 640 + x] = target && (!source || view_destination == 0)
                                                      ? frame.pixels()[size_t(ty) * 640 + tx]
                                                  : source ? transition_source.pixels()[size_t(sy) * 640 + sx]
                                                           : 0;
          }
        display.present(slide, colours);
      }
      cockpit_view = view_destination;
      view_destination = -1;
      view_command = -1;
      view_cooldown = 2;
      previous = SDL_GetTicks64();
      accumulator = 0;
    }
    display.present(frame, colours);
    if(view_cooldown)
      --view_cooldown;
    else if(view_command >= 0) {
      transition_source = frame;
      if(view_command == 2)
        external_camera.enter();
      if(view_command == 3)
        external_camera.leave();
      view_destination = view_command == 2   ? 4
                         : view_command == 3 ? 0
                         : view_command == 0 ? 1
                         : view_command == 1 ? 0
                         : view_command == 4 ? 2
                         : view_command == 5 ? 3
                                             : 0;
    }
    if(frames && ++rendered >= frames)
      break;
    SDL_Delay(4);
  }
  if(audio) {
    for(auto voice : speech_voices)
      audio->stop(voice);
    for(auto const &[id, voice] : tone_voices)
      audio->stop(voice);
  }
  if(result.closed || result.ended) {
    result.results = world.results();
    result.flags = world.flags;
  }
  if(!screenshot.empty())
    frame.save(screenshot, colours);
  std::cout << "Mission: " << world.tick_count() << " live ticks, " << scene.actors.size()
            << " actors, status " << result.status << '\n';
  result.options = options;
  return result;
}
} // namespace earthsiege2
