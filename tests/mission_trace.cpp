// Diagnostic companion to the analysis tree's original-process tick probe.
#include "render/scene_renderer.h"
#include "simulation/fixed_math.h"
#include "simulation/mission_runtime.h"
#include "support/mission_controls.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
using namespace earthsiege2;
int main(int argc, char **argv) try {
  bool plan_route = argc == 7 && std::string_view{argv[5]} == "--route";
  if(argc != 5 && argc != 6 && !plan_route)
    throw std::runtime_error{
        "expected resources, handoff directory, ticks, output and optional inputs or --route control-output"};
  resource_store resources{argv[1]};
  std::filesystem::path handoff{argv[2]};
  auto script = read_mission_script(read_file(handoff / "script.dat"));
  auto squad = read_squad(read_file(handoff / "player.mec"));
  auto vars = read_file(handoff / "mission.var");
  binary_reader in{vars};
  std::array<int16_t, 1000> flags;
  for(auto &value : flags)
    value = in.integer<int16_t>();
  scene_loader loader{resources};
  auto scene = loader.load(script, squad.members);
  scene_renderer renderer{resources, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{resources, script, scene, rigs, squad.members, flags, [&](size_t id) {
                          return renderer.replace_model(scene, id);
                        }};
  world.settings(script.header[7], script.header[5]);
  world.show_alert = [](int status) { return status == 9 ? 1 : -1; };
  int command{};
  bool finished{};
  world.primary_command = [&](pilot_controls &input) {
    fixture::mission_command(world, command, input);
    return false;
  };
  std::ofstream out{argv[4]};
  if(!out)
    throw std::runtime_error{"cannot create trace"};
  auto point = [&](auto const &p) { out << '[' << p[0] << ',' << p[1] << ',' << p[2] << ']'; };
  auto array = [&](auto const &values) {
    out << '[';
    bool comma = false;
    for(auto v : values) {
      if(comma)
        out << ',';
      comma = true;
      out << int(v);
    }
    out << ']';
  };
  auto snapshot = [&] {
    out << "{\"tick\":" << world.tick_count() << ",\"rng\":\"";
    auto const &rng = scene.random.snapshot();
    out << std::hex << std::setfill('0');
    for(auto word : rng.words)
      out << std::setw(2) << (word & 255) << std::setw(2) << (word >> 8);
    out << std::setw(2) << rng.first << std::setw(2) << rng.second << std::dec << "\",\"flags\":[";
    for(size_t i = 0; i < world.flags.size(); ++i) {
      if(i)
        out << ',';
      out << world.flags[i];
    }
    out << "],\"firing_line\":[";
    bool first_point = true;
    for(auto const &point : world.motion().firing_line()) {
      if(!first_point)
        out << ',';
      first_point = false;
      array(point);
    }
    out << "],\"objects\":[";
    bool first = true;
    for(auto const &unit : world.combat().ordered_units()) {
      if(!first)
        out << ',';
      first = false;
      auto const &actor = scene.actors[unit.id];
      out << "{\"id\":" << unit.id << ",\"kind\":" << int(actor.kind) << ",\"group\":" << actor.group
          << ",\"type\":" << actor.type << ",\"roster\":" << actor.roster
          << ",\"player\":" << int(unit.player) << ",\"position\":";
      point(actor.position);
      out << ",\"angles\":[" << actor.pitch << ',' << actor.roll << ',' << actor.heading << ']'
          << ",\"waiting\":" << int(unit.waiting) << ",\"target\":" << unit.target
          << ",\"destroyed\":" << int(unit.destroyed) << ",\"engaged\":" << int(unit.engaged);
      out << ",\"radar\":" << int(unit.radar) << ",\"active\":" << int(unit.active)
          << ",\"action_held\":" << int(unit.action_held) << ",\"los_timer\":" << unit.los_timer
          << ",\"decay_timer\":" << unit.decay_timer << ",\"sight_height\":" << unit.sight_height;
      std::vector<int> contacts, los;
      for(auto const &other : world.combat().ordered_units()) {
        contacts.push_back(std::ranges::find(unit.contacts, int(other.id)) != unit.contacts.end());
        los.push_back(unit.los.at(other.id));
      }
      out << ",\"contacts\":";
      array(contacts);
      out << ",\"los\":";
      array(los);
      if(actor.kind != actor_kind::structure) {
        auto const &state = actor.kind == actor_kind::herc ? world.ai().state(unit.id).policy.brain
                                                           : world.aircraft().state(unit.id).brain;
        out << ",\"state\":" << state.index << ",\"countdown\":" << state.countdown
            << ",\"state_ticks\":" << state.elapsed;
      }
      if(actor.kind == actor_kind::herc && world.aircraft().flies(unit.id)) {
        auto const &f = world.aircraft().state(unit.id).flight->state();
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
      if(actor.kind == actor_kind::herc)
        out << ",\"speed\":"
            << (world.motion().walker(unit.id) ? world.motion().walker(unit.id)->state().speed : 0)
            << ",\"twist\":" << unit.twist;
      if(auto h = world.combat().herc(unit.id)) {
        auto const &turret = unit.player ? world.pilot().turret() : world.ai().state(unit.id).torso->state;
        out << ",\"turret\":";
        array(std::array{turret.twist_rate, turret.pitch_rate, turret.twist, turret.pitch});
        out << ",\"nodes\":[";
        bool first_node = true;
        for(auto const &node : world.combat().model(unit.id).pose->transforms()) {
          if(!first_node)
            out << ',';
          first_node = false;
          std::array<int32_t, 12> values;
          std::copy(node.basis.begin(), node.basis.end(), values.begin());
          std::copy(node.translation.begin(), node.translation.end(), values.begin() + 9);
          array(values);
        }
        out << ']';
        out << ",\"components\":[";
        array(h->health.components.main);
        out << ',';
        array(h->health.components.internals);
        out << ',';
        array(h->health.components.active);
        out << ']';
        out << ",\"power\":" << h->power.pool << ",\"shields\":";
        auto const &shield = h->health.shields;
        array(std::array{shield.front, shield.rear, shield.balance, shield.capacity, shield.original});
        out << ",\"lock_timers\":";
        array(h->power.timers);
        out << ",\"locks\":";
        array(h->power.locks);
        out << ",\"weapons\":[";
        for(size_t j = 0; j < h->weapons.size(); ++j) {
          if(j)
            out << ',';
          auto const &w = h->weapons[j];
          if(!w.id || w.id == 27) {
            out << "null";
            continue;
          }
          out << "{\"refire\":" << w.refire << ",\"destroyed\":" << int(w.destroyed)
              << ",\"recent\":" << int(w.recent);
          if(!equipment_pod(w.id))
            out << ",\"supply\":" << (ammunition_weapon(w.id) ? w.rounds : w.charge);
          out << '}';
        }
        out << ']';
        if(unit.player)
          out << ",\"selected\":" << h->power.selected;
      }
      out << '}';
    }
    out << "],\"projectiles\":[";
    bool first_shot = true;
    for(auto id = world.ordnance().oldest(); id; id = world.ordnance().newer(*id)) {
      auto const &entry = world.ordnance().entry(*id);
      if(!first_shot)
        out << ',';
      first_shot = false;
      out << "{\"pending\":" << int(entry.pending) << ",\"kind\":" << entry.state.index();
      std::visit(
          [&](auto const &s) {
            out << ",\"subtype\":" << s.subtype << ",\"owner\":" << s.owner << ",\"position\":";
            point(s.position);
            if constexpr(!std::is_same_v<std::decay_t<decltype(s)>, beam_tracer>) {
              out << ",\"angles\":";
              array(s.angles);
              out << ",\"speed\":" << s.speed << ",\"age\":" << s.age << ",\"timer\":" << s.timer
                  << ",\"target\":" << s.target;
              if constexpr(std::is_same_v<std::decay_t<decltype(s)>, bullet_state>)
                out << ",\"power\":" << s.power;
              else
                out << ",\"component\":" << s.component << ",\"beep\":" << s.beep;
            }
          },
          entry.state);
      out << '}';
    }
    out << "],\"debris\":[";
    bool first_debris = true;
    for(auto const &e : world.effects().debris()) {
      if(!first_debris)
        out << ',';
      first_debris = false;
      auto const &s = e.state;
      out << "{\"pending\":" << int(e.pending) << ",\"position\":";
      point(s.position);
      out << ",\"angles\":";
      array(s.angles);
      out << ",\"velocity\":";
      array(s.velocity);
      out << ",\"spin\":" << s.spin << ",\"radius\":" << s.radius << ",\"child\":" << s.child
          << ",\"effect\":" << s.death_effect << ",\"timer\":" << s.timer << '}';
    }
    out << "],\"alert\":" << world.final_status << ",\"finished\":" << int(finished) << ",\"groups\":[";
    for(size_t g = 0; g < scene.groups.size(); ++g) {
      if(g)
        out << ',';
      auto const &state = world.rules().group(g);
      out << "{\"order\":" << state.order << ",\"cursor\":" << state.cursor
          << ",\"deployment\":" << scene.groups[g].deployment << '}';
    }
    out << "]}\n";
  };
  auto control_data = argc == 6 ? read_file(argv[5]) : std::vector<uint8_t>{};
  binary_reader input_stream{control_data};
  std::ofstream planned;
  if(plan_route) {
    planned.open(argv[6], std::ios::binary);
    if(!planned)
      throw std::runtime_error{"cannot write control plan"};
  }
  snapshot();
  for(int tick = 0; tick < std::stoi(argv[3]); ++tick) {
    pilot_controls controls;
    if(argc == 6) {
      controls.turn = input_stream.integer<int16_t>();
      controls.throttle = input_stream.integer<int16_t>();
      controls.twist = input_stream.integer<int16_t>();
      controls.pitch = input_stream.integer<int16_t>();
      controls.fire = input_stream.integer<uint8_t>();
      input_stream.integer<uint8_t>();
      command = input_stream.integer<int16_t>();
    }
    if(plan_route) {
      auto const &actor = scene.actors[world.player()];
      auto goal = world.rules().waypoint(actor.group, world.rules().group(actor.group).cursor + 1);
      auto error = goal ? wrap_word(point_bearing(*goal, actor.position) - actor.heading) : 0;
      int wanted = goal && std::abs(int(error)) < 4000 ? 1024 : 0;
      int throttle = world.motion().walker(world.player())->state().throttle;
      controls.throttle = throttle < wanted ? -256 : throttle > wanted ? 256 : 0;
      int turn = std::clamp(int(error) / 32, -256, 256);
      controls.turn = int16_t(controls.throttle > 60 ? turn : -turn);
      std::array<int16_t, 6> packet{controls.turn, controls.throttle, 0, 0, 0, 0};
      for(auto value : packet) {
        planned.put(char(uint16_t(value) & 255));
        planned.put(char(uint16_t(value) >> 8));
      }
    }
    // Captures inject a built device packet, after native button-latch filtering.
    world.ordnance().trigger_latched = false;
    finished = world.step(controls);
    snapshot();
    world.prepare_draw();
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
  return 1;
}
