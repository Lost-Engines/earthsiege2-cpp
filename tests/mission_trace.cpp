// Diagnostic companion to the analysis tree's original-process tick probe.
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/fixed_math.h"
#include "simulation/mission_clock.h"
#include "simulation/mission_runtime.h"
#include "support/mission_controls.h"
namespace fixture = earthsiege2::fixture;
using earthsiege2::actor_kind;
using earthsiege2::aim_angles;
using earthsiege2::ammunition_weapon;
using earthsiege2::beam_tracer;
using earthsiege2::binary_reader;
using earthsiege2::bullet_state;
using earthsiege2::equipment_pod;
using earthsiege2::fast_distance_2d;
using earthsiege2::flyer_altitude;
using earthsiege2::flyer_controls;
using earthsiege2::flyer_pitch;
using earthsiege2::flyer_steer;
using earthsiege2::mission_runtime;
using earthsiege2::pilot_controls;
using earthsiege2::point_bearing;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::vec3;
using earthsiege2::weapon_spent;
using earthsiege2::wrap_word;
using earthsiege2::write_results;
int main(int argc, char **argv) try {
  bool combat_route = argc == 7 && std::string_view{argv[5]} == "--combat-route";
  bool recon_route = argc == 7 && std::string_view{argv[5]} == "--recon-route";
  bool objective_route = argc == 7 && std::string_view{argv[5]} == "--objective-route";
  bool directed_route = combat_route || recon_route || objective_route;
  bool plan_route = directed_route || (argc == 7 && std::string_view{argv[5]} == "--route");
  bool timed = argc == 8 && std::string_view{argv[6]} == "--intervals";
  std::ifstream intervals;
  if(timed) {
    intervals.open(argv[7]);
  }
  earthsiege2::mission_clock clock{0};
  uint64_t now{0};
  if(argc != 5 && argc != 6 && !plan_route && !timed) {
    throw std::runtime_error{
        "expected resources, handoff directory, ticks, output and optional "
        "inputs [--intervals ms-file] or --route/--combat-route/--recon-route/--objective-route control-output"};
  }
  resource_store resources{argv[1]};
  std::filesystem::path handoff{argv[2]};
  auto script = read_mission_script(read_file(handoff / "script.dat"));
  auto squad = read_squad(read_file(handoff / "player.mec"));
  auto vars = read_file(handoff / "mission.var");
  binary_reader in{vars};
  std::array<int16_t, 1000> flags;
  for(auto &value : flags) {
    value = in.integer<int16_t>();
  }
  scene_loader loader{resources};
  auto scene = loader.load(script, squad.members);
  scene_renderer renderer{resources, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{resources, script, scene, rigs, squad.members, flags, [&](size_t id){
    return renderer.replace_model(scene, id);
  }};
  world.show_alert = fixture::accept_mission_ending;
  int command{0};
  bool finished{false};
  world.primary_command = [&](pilot_controls &input){
    return fixture::mission_command(world, command, input);
  };
  std::ofstream out{argv[4]};
  if(!out) {
    throw std::runtime_error{"cannot create trace"};
  }
  auto point{[&](auto const &p){out << '[' << p[0] << ',' << p[1] << ',' << p[2] << ']';}};
  auto array{[&](auto const &values){
    out << '[';
    bool comma{false};
    for(auto v : values) {
      if(comma) {
        out << ',';
      }
      comma = true;
      out << int(v);
    }
    out << ']';
  }};
  auto snapshot{[&]{
    out << "{\"tick\":" << world.tick_count() << ",\"rng\":\"";
    auto const &rng{scene.random.snapshot()};
    out << std::hex << std::setfill('0');
    for(auto word : rng.words) {
      out << std::setw(2) << (word & 255) << std::setw(2) << (word >> 8);
    }
    out << std::setw(2) << rng.first << std::setw(2) << rng.second << std::dec << "\",\"flags\":[";
    for(size_t i{0}; i < world.flags.size(); ++i) {
      if(i) {
        out << ',';
      }
      out << world.flags[i];
    }
    out << "],\"firing_line\":[";
    bool first_point{true};
    for(auto const &point : world.motion().firing_line()) {
      if(!first_point) {
        out << ',';
      }
      first_point = false;
      array(point);
    }
    out << "],\"objects\":[";
    bool first{true};
    for(auto const &unit : world.combat().ordered_units()) {
      if(!first) {
        out << ',';
      }
      first = false;
      auto const &actor{scene.actors[unit.id]};
      out << "{\"id\":" << unit.id << ",\"kind\":" << int(actor.kind) << ",\"group\":" << actor.group
          << ",\"type\":" << actor.type << ",\"roster\":" << actor.roster
          << ",\"player\":" << int(unit.player) << ",\"position\":";
      point(actor.position);
      out << ",\"angles\":[" << actor.pitch << ',' << actor.roll << ',' << actor.heading << ']'
          << ",\"waiting\":" << int(unit.waiting) << ",\"target\":" << unit.target
          << ",\"destroyed\":" << int(unit.destroyed)
          << ",\"immobile\":" << int(unit.immobile) << ",\"engaged\":" << int(unit.engaged);
      out << ",\"radar\":" << int(unit.radar) << ",\"active\":" << int(unit.active)
          << ",\"action_held\":" << int(unit.action_held) << ",\"los_timer\":" << unit.los_timer
          << ",\"decay_timer\":" << unit.decay_timer << ",\"sight_height\":" << unit.sight_height;
      std::vector<int> contacts;
      std::vector<int> los;
      for(auto const &other : world.combat().ordered_units()) {
        contacts.push_back(std::ranges::find(unit.contacts, int(other.id)) != unit.contacts.end());
        los.push_back(unit.los.at(other.id));
      }
      out << ",\"contacts\":";
      array(contacts);
      out << ",\"los\":";
      array(los);
      if(actor.kind != actor_kind::structure) {
        auto const &state{actor.kind == actor_kind::herc ? world.ai().state(unit.id).policy.brain
                                                           : world.aircraft().state(unit.id).brain};
        out << ",\"state\":" << state.index << ",\"countdown\":" << state.countdown
            << ",\"state_ticks\":" << state.elapsed;
      }
      if(actor.kind == actor_kind::herc && world.aircraft().flies(unit.id)) {
        auto const &f{world.aircraft().state(unit.id).flight->state()};
        out << ",\"flight\":{\"body\":";
        array(f.body);
        out << ",\"world\":";
        array(f.world);
        out << ",\"rates\":";
        array(f.rates);
        out << ",\"throttle\":" << f.throttle << ",\"bank_rate\":" << f.bank_rate << ",\"inverse\":";
        std::array<int32_t, 12> inverse;
        std::copy(f.inverse.basis.begin(), f.inverse.basis.end(), inverse.begin());
        std::copy(f.inverse.translation.begin(), f.inverse.translation.end(), inverse.begin() + 9);
        array(inverse);
        out << '}';
      }
      if(actor.kind == actor_kind::herc) {
        out << ",\"speed\":"
            << (world.motion().walker(unit.id) ? world.motion().walker(unit.id)->state().speed : 0)
            << ",\"twist\":" << unit.twist;
      }
      {
        out << ",\"nodes\":[";
        bool first_node{true};
        for(auto const &node : world.combat().model(unit.id).pose->transforms()) {
          if(!first_node) {
            out << ',';
          }
          first_node = false;
          std::array<int32_t, 12> values;
          std::copy(node.basis.begin(), node.basis.end(), values.begin());
          std::copy(node.translation.begin(), node.translation.end(), values.begin() + 9);
          array(values);
        }
        out << ']';
      }
      if(auto walker = world.motion().walker(unit.id)) {
        auto const &s{walker->state()};
        auto const &g{walker->controller().state()};
        auto const &a{walker->controller().playback().state()};
        out << ",\"walking\":";
        array(std::array<int32_t, 8>{g.turn_rate, s.rate, s.throttle, s.unstick,
                                     s.bias, s.backing, a.sequence, a.request});
      }
      if(auto h = world.combat().herc(unit.id)) {
        auto const &turret{unit.player ? world.pilot().turret() : world.ai().state(unit.id).torso->state};
        out << ",\"turret\":";
        array(std::array{turret.twist_rate, turret.pitch_rate, turret.twist, turret.pitch});
        out << ",\"components\":[";
        array(h->health.components.main);
        out << ',';
        array(h->health.components.internals);
        out << ',';
        array(h->health.components.active);
        out << ']';
        out << ",\"power\":" << h->power.pool << ",\"shields\":";
        auto const &shield{h->health.shields};
        array(std::array{shield.front, shield.rear, shield.balance, shield.capacity, shield.original});
        out << ",\"lock_timers\":";
        array(h->power.timers);
        out << ",\"locks\":";
        array(h->power.locks);
        out << ",\"weapons\":[";
        for(size_t j{0}; j < h->weapons.size(); ++j) {
          if(j) {
            out << ',';
          }
          auto const &w{h->weapons[j]};
          if(!w.id || w.id == 27) {
            out << "null";
            continue;
          }
          out << "{\"refire\":" << w.refire << ",\"destroyed\":" << int(w.destroyed)
              << ",\"recent\":" << int(w.recent);
          if(!equipment_pod(w.id)) {
            out << ",\"supply\":" << (ammunition_weapon(w.id) ? w.rounds : w.charge);
          }
          out << '}';
        }
        out << ']';
        if(unit.player) {
          out << ",\"selected\":" << h->power.selected;
        }
      }
      out << '}';
    }
    out << "],\"projectiles\":[";
    bool first_shot{true};
    for(auto id = world.ordnance().oldest(); id; id = world.ordnance().newer(*id)) {
      auto const &entry{world.ordnance().entry(*id)};
      if(!first_shot) {
        out << ',';
      }
      first_shot = false;
      out << "{\"pending\":" << int(entry.pending) << ",\"kind\":" << entry.state.index();
      std::visit(
          [&](auto const &s){
            out << ",\"subtype\":" << s.subtype << ",\"owner\":" << s.owner << ",\"position\":";
            point(s.position);
            if constexpr(!std::is_same_v<std::decay_t<decltype(s)>, beam_tracer>) {
              out << ",\"angles\":";
              array(s.angles);
              out << ",\"speed\":" << s.speed << ",\"age\":" << s.age << ",\"timer\":" << s.timer
                  << ",\"target\":" << s.target;
              if constexpr(std::is_same_v<std::decay_t<decltype(s)>, bullet_state>) {
                out << ",\"power\":" << s.power;
              } else {
                out << ",\"component\":" << s.component << ",\"beep\":" << s.beep;
              }
            }
          },
          entry.state);
      out << '}';
    }
    out << "],\"debris\":[";
    bool first_debris{true};
    for(auto const &e : world.effects().debris()) {
      if(!first_debris) {
        out << ',';
      }
      first_debris = false;
      auto const &s{e.state};
      out << "{\"pending\":" << int(e.pending) << ",\"position\":";
      point(s.position);
      out << ",\"angles\":";
      array(s.angles);
      out << ",\"velocity\":";
      array(s.velocity);
      out << ",\"spin\":" << s.spin << ",\"radius\":" << s.radius << ",\"child\":" << s.child
          << ",\"effect\":" << s.death_effect << ",\"timer\":" << s.timer << '}';
    }
    for(auto pool : {5, 8}) {
      out << (pool == 5 ? "],\"explosions\":[" : "],\"fires\":[");
      bool first{true};
      for(auto const &e : world.effects().snapshots()) {
        if(e.pool != pool) continue;
        if(!first) out << ',';
        first = false;
        out << "{\"pending\":" << int(e.pending) << ",\"owner\":" << e.owner
            << ",\"tag\":" << e.tag << ",\"frame\":" << e.frame << ",\"timer\":" << e.timer
            << ",\"radius\":" << e.radius << ",\"position\":";
        point(e.position);
        if(pool == 5) {
          out << ",\"type\":" << e.type;
        } else {
          out << ",\"loops\":" << e.loops;
        }
        out << '}';
      }
    }
    out << "],\"alert\":" << world.final_status << ",\"finished\":" << int(finished) << ",\"groups\":[";
    for(size_t g{0}; g < scene.groups.size(); ++g) {
      if(g) {
        out << ',';
      }
      auto const &state{world.rules().group(g)};
      out << "{\"order\":" << state.order << ",\"cursor\":" << state.cursor
          << ",\"deployment\":" << scene.groups[g].deployment << '}';
    }
    out << "]}\n";
  }};
  auto control_data = (argc == 6 || timed) ? read_file(argv[5]) : std::vector<uint8_t>{};
  binary_reader input_stream{control_data};
  std::ofstream planned;
  if(plan_route) {
    planned.open(argv[6], std::ios::binary);
    if(!planned) {
      throw std::runtime_error{"cannot write control plan"};
    }
  }
  std::optional<vec3<int32_t>> detour;
  auto progress_position = scene.actors[world.player()].position;
  int detour_until{0};
  bool withdrawing{false};
  snapshot();
  for(int tick{0}; tick < std::stoi(argv[3]); ++tick) {
    pilot_controls controls;
    if(argc == 6 || timed) {
      controls.turn = input_stream.integer<int16_t>();
      controls.throttle = input_stream.integer<int16_t>();
      controls.twist = input_stream.integer<int16_t>();
      controls.pitch = input_stream.integer<int16_t>();
      controls.fire = input_stream.integer<uint8_t>();
      input_stream.integer<uint8_t>();
      command = input_stream.integer<int16_t>();
    }
    if(plan_route) {
      auto const &actor{scene.actors[world.player()]};
      auto goal = world.rules().waypoint(actor.group, world.rules().group(actor.group).cursor + 1);
      bool attacking{false};
      bool linking = objective_route && (script.header[3] == 3 || script.header[3] == 7) &&
                     !world.rules().player_state().datalink_complete;
      if(linking) {
        auto target = world.rules().order_target(actor.group);
        if(target >= 0) {
          goal = scene.actors.at(target).position;
        }
      }
      int range{0};
      int firing_range = 100000;
      int approach_range{30000};
      command = 0;
      if(directed_route) {
        // Plan ordinary controls only. Both runtimes subsequently replay the
        // saved stream; no mission state or expected trace is synthesized here.
        auto const &self{world.combat().unit(world.player())};
        auto const &herc{*world.combat().herc(world.player())};
        if(herc.power.selected >= 0) {
          auto const &weapon{herc.weapons.at(herc.power.selected)};
          auto const &type{world.combat().catalog.weapons.at(weapon.id)};
          firing_range = type.range;
          approach_range = std::clamp(type.range / 2, 5000, 30000);
        }
        if(!herc.health.radar) {
          command = 0x13;
        } else if(!world.aircraft().flies(world.player()) && herc.auto_track == linking) {
          command = 0x14;
        } else if(herc.power.selected >= 0 && weapon_spent(herc.weapons.at(herc.power.selected))) {
          command = 0x11;
        } else if(tick % 32 == 1) {
          command = 0x28;
        }
        if(combat_route && self.target >= 0) {
          auto const &target{world.combat().unit(self.target)};
          if(target.side && !target.destroyed && !target.waiting) {
            goal = target.position;
            attacking = true;
            range = fast_distance_2d(target.position[0] - actor.position[0],
                                     target.position[1] - actor.position[1]);
          }
        }
      }
      // A completed objective stays at status 10 while enemies remain in
      // contact. Withdraw only after the ordinary mission poll confirms it;
      // reaching the final waypoint alone does not complete an assault.
      if(directed_route && world.rules().status() == 10 && world.rules().outstanding() < 0 &&
         !withdrawing) {
        withdrawing = true;
        detour.reset();
        std::cerr << "Objectives complete; withdrawing at tick " << tick << '\n';
      }
      if(withdrawing) {
        goal = world.rules().waypoint(actor.group, 0);
        attacking = false;
        command = 0;
      } else if(!goal && world.aircraft().flies(world.player())) {
        goal = world.rules().waypoint(actor.group, 0);
      }
      auto goal_distance = goal ? fast_distance_2d((*goal)[0] - actor.position[0],
                                                  (*goal)[1] - actor.position[1]) : 0;
      if(directed_route && tick && tick % 400 == 0) {
        auto travelled = fast_distance_2d(actor.position[0] - progress_position[0],
                                          actor.position[1] - progress_position[1]);
        if(goal && (!linking || goal_distance >= 7500) && (!withdrawing || goal_distance >= 10000) &&
           (!attacking || range > approach_range) && travelled < 5000) {
          auto dx = (*goal)[0] - actor.position[0];
          auto dy = (*goal)[1] - actor.position[1];
          auto extent = std::max({std::abs(dx), std::abs(dy), 1});
          detour = actor.position;
          (*detour)[0] -= int32_t(int64_t(dy) * 75000 / extent);
          (*detour)[1] += int32_t(int64_t(dx) * 75000 / extent);
          detour_until = tick + 1800;
          std::cerr << "Steering around obstacle at tick " << tick << '\n';
        }
        progress_position = actor.position;
      }
      if(detour) {
        if(tick >= detour_until || fast_distance_2d((*detour)[0] - actor.position[0],
                                                   (*detour)[1] - actor.position[1]) < 10000) {
          detour.reset();
        } else {
          goal = detour;
          attacking = false;
        }
      }
      bool arrived = withdrawing && goal && !detour && goal_distance < 5000;
      auto error = goal && !arrived ? wrap_word(point_bearing(*goal, actor.position) - actor.heading) : 0;
      int wanted = goal && !arrived && (!linking || goal_distance >= 7500) && std::abs(int(error)) < 4000 &&
                   (!attacking || range > approach_range) ? 1024 : 0;
      controls.fire = attacking && range < firing_range && std::abs(int(error)) < 4000;
      if(auto walker = world.motion().walker(world.player())) {
        int throttle = walker->state().throttle;
        controls.throttle = throttle < wanted ? -256 : throttle > wanted ? 256 : 0;
        int turn = std::clamp(int(error) / 32, -256, 256);
        controls.turn = int16_t(controls.throttle > 60 ? turn : -turn);
      } else if(world.aircraft().flies(world.player())) {
        auto const &flight{*world.aircraft().state(world.player()).flight};
        auto const &pose{flight.state()};
        flyer_controls steering;
        steering.position = pose.position;
        steering.angles = pose.angles;
        steering.rates = pose.rates;
        steering.bank_rate = pose.bank_rate;
        steering.ground = scene.ground.height_at(actor.position[0], actor.position[1]);
        auto altitude = steering.ground + std::min(15000, flight.parameters().max_altitude - 1000);
        auto elevator = flyer_altitude(steering, altitude);
        if(attacking && range < 120000) {
          auto aim = aim_angles(actor.position, *goal);
          elevator = flyer_pitch(steering, aim[0]);
          controls.fire = std::abs(int(error)) < 1500 &&
                          std::abs(int(wrap_word(aim[0] - pose.angles[0]))) < 1500;
        }
        auto axes = flyer_steer(steering, error, elevator);
        controls.turn = wrap_word(axes[0]);
        controls.throttle = wrap_word(axes[1]);
        controls.twist = wrap_word(axes[2]);
        controls.pitch = pose.throttle < 512 ? 256 : pose.throttle > 512 ? -256 : 0;
      } else {
        throw std::runtime_error{"route recorder requires a walking or flying player"};
      }
      std::array<int16_t, 6> packet{controls.turn, controls.throttle, controls.twist, controls.pitch,
                                    int16_t(controls.fire), int16_t(command)};
      for(auto value : packet) {
        planned.put(char(uint16_t(value) & 255));
        planned.put(char(uint16_t(value) >> 8));
      }
    }
    // Captures inject a built device packet, after native button-latch filtering.
    world.ordnance().trigger_latched = false;
    int16_t delta{81};
    if(timed) {
      unsigned ms{0};
      if(!(intervals >> ms) || ms < 40 || ms > 15000) {
        throw std::runtime_error{"expected one interval of 40..15000 ms per tick"};
      }
      now += ms;
      delta = clock.advance(now);
    }
    finished = world.step(controls, delta);
    snapshot();
    fixture::prepare_mission_frame(world);
    world.take_events();
    if(finished) {
      auto results = write_results(world.results());
      std::ofstream file{std::string{argv[4]} + ".results.dat", std::ios::binary};
      file.write(reinterpret_cast<char const *>(results.data()), std::streamsize(results.size()));
      std::cerr << "Mission ended at tick " << world.tick_count() << " with status " << world.final_status
                << '\n';
      break;
    }
  }
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}
