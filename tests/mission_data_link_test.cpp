#include <cstdlib>
#include <iostream>
#include "campaign/practice.h"
#include "render/scene_renderer.h"
#include "simulation/fixed_math.h"
#include "simulation/mission_runtime.h"
#include "simulation/navigation.h"
using earthsiege2::actor_kind;
using earthsiege2::campaign_catalog;
using earthsiege2::combat_event_kind;
using earthsiege2::export_squad;
using earthsiege2::load_career_mission;
using earthsiege2::mission_compilation;
using earthsiege2::mission_runtime;
using earthsiege2::point_bearing;
using earthsiege2::random_state;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::start_career;
using earthsiege2::start_practice;
using earthsiege2::wrap_word;
namespace {
void require(bool value, std::string const &why) {
  if(!value) {
    throw std::runtime_error{why};
  }
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"expected resources"};
  }
  resource_store resources{argv[1]};
  campaign_catalog catalog{resources};
  std::array<int16_t, 1000> downloaded_flags{};
  for(auto name : {"train2", "c1_08", "c1_09", "c2_04", "c3_03", "c5_01", "c5_03", "c5_06"}) {
    auto prefix = std::string{name} + ": ";
    random_state random;
    auto game = start_career(catalog, "TRANSFER TEST", 1, random);
    mission_compilation compiled;
    if(std::string_view{name} == "train2") {
      compiled = start_practice(resources, catalog, game, random, {.mission = 1, .skill = 1});
    } else {
      game.career.stage = name[1] - '0';
      game.career.mission = (name[3] - '0') * 10 + name[4] - '0' - 1;
      if(std::string_view{name} == "c1_09") {
        game.flags = downloaded_flags;
      }
      game.flags[0] = 1;                                                       // The preceding mission was won.
      compiled = load_career_mission(resources, catalog, game, random);
    }
    auto squad = export_squad(game);
    require(compiled.script.header[3] == 3 || compiled.script.header[3] == 7,
            prefix + "data-link mission branch not selected");
    scene_loader loader{resources};
    auto scene = loader.load(compiled.script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    mission_runtime world{resources, compiled.script, scene, rigs, squad.members, game.flags, [&](size_t id){
                            return renderer.replace_model(scene, id);
                          }};
    auto player = world.player();
    auto subject = world.rules().order_target(scene.actors[player].group);
    require(subject >= 0, prefix + "missing authored transfer subject");
    require(!world.combat().unit(subject).destroyed && !world.combat().unit(subject).waiting,
            prefix + "transfer subject unavailable at mission start");
    auto aim = [&](int32_t range, int16_t turn = 0){
      auto target = scene.actors[subject].position;
      auto position = target;
      position[1] -= range;
      world.motion().place(player, position, wrap_word(point_bearing(target, position) + turn));
      world.combat().refresh();
    };
    std::vector<int> messages;
    auto tick = [&]{
      require(!world.step({}), prefix + "mission ended during transfer");
      world.prepare_draw();
      for(auto const &event : world.take_events()) {
        if(event.kind == combat_event_kind::message && event.other == 0 && event.value >= 0x34 &&
           event.value <= 0x38) {
          messages.push_back(event.value);
      }
        }
    };
    // Initial deployment and the deciding-state countdown precede player think.
    for(int i = 0; i < 10; ++i) {
      tick();
    }
    messages.clear();
    aim(5000);
    tick();
    require(world.rules().player_state().link_step == 1, prefix + "did not start transfer");
    aim(5000, -32768);
    tick();
    require(world.rules().player_state().link_step == 0 && messages == std::vector<int>{0x34, 0x38},
            prefix + "aim break did not abort transfer");
    messages.clear();
    aim(5000);
    tick();
    aim(15000);
    tick();
    require(world.rules().player_state().link_step == 0 && messages == std::vector<int>{0x34, 0x38},
            prefix + "range break did not abort transfer");
    messages.clear();
    size_t ticks{};
    while(!world.rules().player_state().datalink_complete && ticks < 200) {
      // Keep the controlled player pose relative to the authored subject. This
      // also covers C2_04's moving vehicle without replacing its AI or orders.
      aim(5000);
      tick();
      ++ticks;
    }
    require(world.rules().player_state().datalink_complete, prefix + "transfer never completed");
    require(messages == std::vector<int>{0x34, 0x35, 0x36, 0x37}, prefix + "transfer message order");
    require(ticks == 126, prefix + "wrong transfer duration: " + std::to_string(ticks));
    world.rules().evaluate_objectives();
    if(std::string_view{name} == "c1_08") {
      require(world.flags[321] == 1, prefix + "download did not reach the campaign flag");
      downloaded_flags = world.flags;
    }
    // Completion is latched even after moving away and turning around.
    messages.clear();
    aim(30000, -32768);
    tick();
    require(world.rules().player_state().datalink_complete && messages.empty(),
            prefix + "completed transfer restarted or aborted");
    std::cout << name << ": subject " << subject << ", " << ticks << " complete mission ticks\n";
  }
  for(bool won : {false, true}) {
    random_state random;
    auto game = start_career(catalog, "TRANSFER CONTINUITY", 1, random);
    game.career.stage = 1;
    game.career.mission = 9;
    game.flags = downloaded_flags;
    game.flags[0] = won;
    auto next = load_career_mission(resources, catalog, game, random);
    auto squad = export_squad(game);
    auto scene = scene_loader{resources}.load(next.script, squad.members);
    size_t allies{};
    for(auto const &actor : scene.actors) {
      if(actor.kind == actor_kind::herc && actor.group != 0 && actor.side == 0) {
        ++allies;
    }
      }
    require(allies == 4, "C1_10 did not retain the completed download after C1_09");
  }
  std::cout << "C1_08's live download enables C1_10's four allies after either C1_09 outcome\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}
