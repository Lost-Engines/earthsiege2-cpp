#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/fixed_math.h"
#include "simulation/mission_drop_pods.h"
#include "simulation/mission_rules.h"
using earthsiege2::activate_mission_action;
using earthsiege2::actor_kind;
using earthsiege2::binary_reader;
using earthsiege2::combat_event;
using earthsiege2::combat_events;
using earthsiege2::compile_mission;
using earthsiege2::counter_source;
using earthsiege2::evaluate_mission_objectives;
using earthsiege2::fast_distance_2d;
using earthsiege2::mission_area_contains;
using earthsiege2::mission_block;
using earthsiege2::mission_combat;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_drop_pods;
using earthsiege2::mission_motion;
using earthsiege2::mission_record;
using earthsiege2::mission_rule_events;
using earthsiege2::mission_rules;
using earthsiege2::mission_script;
using earthsiege2::mission_table;
using earthsiege2::objective_state;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::update_mission_counters;
using earthsiege2::vec3;
using earthsiege2::wrap_word;
namespace {
void require(bool value, std::string const &label) {
  if(!value) {
    throw std::runtime_error{label};
  }
}
auto record(binary_reader &r, int count)->mission_record {
  mission_record result;
  for(int i = 0; i < count; ++i) {
    result.push_back(r.integer<int16_t>());
  }
  return result;
}
void native_checks(char const *path) {
  auto bytes = read_file(path);
  binary_reader r{bytes};
  r.take(8);
  auto reports = r.integer<uint32_t>();
  for(unsigned i = 0; i < reports; ++i) {
    auto slot = r.integer<int16_t>(), op = r.integer<int16_t>(), initial = r.integer<int16_t>(),
         expected = r.integer<int16_t>();
    std::array<int16_t, 1000> flags{};
    flags.at(slot) = initial;
    update_mission_counters(flags, std::span{&slot, 1}, std::span{&op, 1}, counter_source::out_of_action);
    require(flags[slot] == expected, "report " + std::to_string(i));
  }
  auto objectives = r.integer<uint32_t>();
  for(unsigned i = 0; i < objectives; ++i) {
    auto n = r.integer<uint8_t>();
    bool clear = r.integer<uint8_t>();
    mission_table records;
    std::vector<objective_state> state(n);
    std::vector<bool> values;
    std::array<int16_t, 1000> flags{};
    for(size_t j = 0; j < n; ++j) {
      records.push_back(record(r, 27));
      state[j].counters_applied = r.integer<uint8_t>();
      flags.at(60 + j) = r.integer<int16_t>();
      values.push_back(r.integer<uint8_t>());
    }
    auto status = r.integer<int16_t>(), outstanding = r.integer<int16_t>();
    std::vector<std::pair<bool, int16_t>> expected;
    for(size_t j = 0; j < n; ++j) {
      bool latch = r.integer<uint8_t>();
      auto flag = r.integer<int16_t>();
      expected.emplace_back(latch, flag);
    }
    for(int tick = 0; tick < 2; ++tick) {
      auto actual = evaluate_mission_objectives(
          records, state, flags,
          [&](auto const &row)->std::optional<bool> {
            auto v = values.at(size_t(&row - records.data()));
            switch(row[1]) {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
            case 6:
            case 7:
              return v;
            case 8:
            case 9:
            case 10:
              return !v;
            default:
              return {};
            }
          },
          clear);
      require(actual.status == status && actual.outstanding == outstanding,
              "objective status " + std::to_string(i));
      for(size_t j = 0; j < n; ++j) {
        require(state[j].counters_applied == expected[j].first && flags[60 + j] == expected[j].second,
                "objective counter " + std::to_string(i));
      }
    }
  }
  auto actions = r.integer<uint32_t>();
  for(unsigned i = 0; i < actions; ++i) {
    auto row = record(r, 37);
    bool latch = r.integer<uint8_t>();
    std::array<int16_t, 1000> flags{};
    flags[60] = r.integer<int16_t>();
    bool expected_latch = r.integer<uint8_t>();
    auto expected_flag = r.integer<int16_t>();
    auto count = r.integer<uint16_t>();
    auto expected = record(r, count);
    std::vector<int16_t> messages;
    auto callback = [&](int id){ messages.push_back(int16_t(id)); };
    activate_mission_action(row, latch, flags, callback);
    activate_mission_action(row, latch, flags, callback);
    require(latch == expected_latch && flags[60] == expected_flag && messages == expected,
            "action " + std::to_string(i));
  }
  auto areas = r.integer<uint32_t>();
  for(unsigned i = 0; i < areas; ++i) {
    auto shape = r.integer<int16_t>();
    mission_script script;
    for(int j = 0; j < 2; ++j) {
      mission_record words;
      for(int k = 0; k < 3; ++k) {
        auto v = r.integer<int32_t>();
        words.push_back(wrap_word(v));
        words.push_back(wrap_word(v >> 16));
      }
      script.tables[size_t(mission_block::points)].push_back(words);
    }
    vec3<int32_t> p;
    for(auto &x : p) {
      x = r.integer<int32_t>();
    }
    bool expected = r.integer<uint8_t>();
    require(mission_area_contains(script, {shape, 0, int16_t(shape ? 10 : 1)}, p) == expected,
            "area " + std::to_string(i));
  }
  r.require_end();
  std::cout << reports << " reports, " << objectives << " objective cases, " << actions << " actions and "
            << areas << " area tests match original x86\n";
}
struct events : combat_events, mission_rule_events {
  mission_rules *rules{};
  mission_drop_pods *arrivals{};
  std::vector<size_t> pods, orders;
  std::vector<std::pair<int, bool>> messages;
  void emit(combat_event const &e) override {
    if(rules) {
      rules->handle(e);
    }
  }
  void mission_message(int id, bool command) override {
    messages.emplace_back(id, command);
  }
  void order_changed(size_t group) override {
    orders.push_back(group);
  }
  void launch_drop_pod(size_t group, vec3<int32_t> const &target) override {
    pods.push_back(group);
    if(arrivals) {
      arrivals->launch(group, target);
    }
  }
};
void joined_checks(char const *root, char const *fixture) {
  resource_store resources{root};
  auto data = read_file(fixture);
  binary_reader file{data};
  file.take(8);
  auto blob = [&]{ return file.take(file.integer<uint32_t>()); };
  blob();
  auto squad = read_squad(blob());
  mission_compile_state compile;
  auto source = read_mission_source(resources.read("msn/train8.msn", program::shell));
  auto compiled = compile_mission(source, resources.read("msn/train8.eng", program::shell), compile);
  auto &script = compiled.script;
  scene_loader loader{resources};
  auto scene = loader.load(script, squad.members);
  scene_renderer renderer{resources, scene};
  auto rigs = renderer.rigs(scene);
  events out;
  mission_motion *moving{};
  mission_combat combat{resources, scene, rigs, squad.members, out, [&](size_t id){
                          auto rig = renderer.replace_model(scene, id);
                          if(moving) {
                            moving->replace_rig(id, rig);
                          }
                          return rig;
                        }};
  mission_motion motion{resources, scene, rigs, combat};
  moving = &motion;
  mission_rules rules{resources, script, scene, combat, motion, compile.flags, out};
  out.rules = &rules;
  mission_drop_pods arrivals{resources, scene, combat, rules, out};
  out.arrivals = &arrivals;
  require(scene.groups.size() >= 9 && !scene.groups[2].actors.empty(), "TRAIN8 group binding");
  require(scene.groups[2].deployment < 0 && scene.groups[3].deployment == 0 &&
              scene.groups[4].deployment == 0,
          "TRAIN8 initial deployment");
  auto kill = [&](size_t g){
    auto id = scene.groups[g].actors.front();
    auto h = combat.herc(id);
    require(h != nullptr, "wave member is not a HERC");
    combat.damage(id, 0, 32767);
    require(combat.unit(id).destroyed, "wave leader survived core destruction");
  };
  kill(2);
  require(rules.activated(0) && scene.groups[3].deployment >= 0,
          "kill did not latch action before deployment");
  rules.tick_deployment(3);
  rules.tick_deployment(4);
  require(scene.groups[3].deployment < 0 && scene.groups[4].deployment < 0, "first wave did not deploy");
  kill(3);
  require(rules.activated(1), "second wave action did not fire");
  rules.tick_deployment(5);
  require(scene.groups[5].deployment < 0, "second wave did not deploy");
  kill(5);
  require(rules.activated(2), "drop-pod action did not fire");
  rules.tick_deployment(6);
  rules.tick_deployment(7);
  rules.tick_deployment(6);
  rules.tick_deployment(7);
  require(out.pods == std::vector<size_t>{6, 7}, "drop pods launched more than once or in wrong order");
  require(scene.groups[6].deployment >= 0 && scene.groups[7].deployment >= 0,
          "drop-pod group deployed before landing");
  for(int tick = 0; tick < 300 && arrivals.oldest(); ++tick) {
    for(auto id = arrivals.oldest(); id; id = arrivals.newer(*id)) {
      if(arrivals.tick(*id, 81, {})) {
        arrivals.defer_remove(*id);
    }
      }
    arrivals.flush();
  }
  require(!arrivals.oldest(), "drop pods did not finish opening");
  require(scene.groups[6].deployment < 0 && scene.groups[7].deployment < 0,
          "opened pods did not deploy both groups");
  require(!scene.actors[scene.groups[6].actors.front()].waiting, "landing did not release actors");
  for(auto g : {6, 7}) {
    auto id = scene.groups[g].actors.front();
    auto p = scene.actors[id].position;
    require(motion.walker(id)->state().position == p,
            "arriving HERC kept its pre-deployment motion position");
    motion.move(id, 81);
    require(fast_distance_2d(scene.actors[id].position[0] - p[0], scene.actors[id].position[1] - p[1]) < 5000,
            "first movement returned a delivered HERC to its placeholder position");
  }
  // Objectives follow actual surviving health, with waiting groups retained.
  require(rules.evaluate_objectives().status != 9, "TRAIN8 completed while Cybrids survived");
  for(size_t i = 0; i < scene.actors.size(); ++i) {
    if(scene.actors[i].side == 1 && combat.herc(i) && !combat.unit(i).destroyed) {
      combat.damage(i, 0, 32767);
  }
    }
  require(rules.evaluate_objectives().status == 5, "attacking flyers no longer threaten the defended base");
  for(size_t i = 0; i < scene.actors.size(); ++i) {
    if(scene.actors[i].side == 1 && scene.actors[i].kind == actor_kind::flyer) {
      combat.damage(i, 0, 32767);
  }
    }
  auto result = rules.evaluate_objectives();
  require(result.status == 9 && result.outstanding == -1,
          "TRAIN8 objectives after all attackers lost: status=" + std::to_string(result.status) +
              " outstanding=" + std::to_string(result.outstanding));
  std::cout << "TRAIN8 kill reports trigger both standing waves and two latched drop-pod arrivals; "
               "objectives follow live health\n";
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 4) {
      throw std::runtime_error{"expected rules fixture, game resources and captured squad"};
    }
    native_checks(argv[1]);
    joined_checks(argv[2], argv[3]);
    return EXIT_SUCCESS;
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
