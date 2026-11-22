#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "shell/frontend.h"
#include "simulation/mission_runtime.h"
using earthsiege2::binary_reader;
using earthsiege2::crc32;
using earthsiege2::export_squad;
using earthsiege2::framebuffer;
using earthsiege2::mission_runtime;
using earthsiege2::read_file;
using earthsiege2::read_save;
using earthsiege2::resource_store;
using earthsiege2::restore_stock_order;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::shell_action;
using earthsiege2::shell_frontend;
using earthsiege2::shell_page;
using earthsiege2::write_mission_script;
using earthsiege2::write_results;
using earthsiege2::write_save;
namespace {
void require(bool value, std::string const &why) {
  if(!value) {
    throw std::runtime_error{why};
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and scratch output directory"};
    }
    resource_store resources{argv[1]};
    std::filesystem::path root{argv[2]};
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    shell_frontend ui{resources, root};
    framebuffer frame;
    auto click = [&](int x, int y){
      ui.paint(frame);
      ui.move(x, y);
      ui.mouse(x, y, true);
      ui.paint(frame);
      ui.mouse(x, y, false);
      ui.paint(frame);
    };
    auto save = [&](std::string const &name){
      ui.paint(frame);
      frame.save(root / (name + ".ppm"), ui.colours());
    };
    auto fly = [&](bool killed, int counter){
      require(ui.take_action() == shell_action::mission, "mission was not launched");
      auto squad = export_squad(ui.current_game());
      auto const &script = ui.current_mission().script;
      scene_loader loader{resources};
      auto scene = loader.load(script, squad.members);
      scene_renderer renderer{resources, scene};
      auto rigs = renderer.rigs(scene);
      mission_runtime world{
          resources, script, scene, rigs, squad.members, ui.mission_flags(), [&](size_t id){
            return renderer.replace_model(scene, id);
          }};
      for(int i = 0; i < 1000; ++i) {
        bool cleared = i == 10 || (i >= 20 && i <= 42);
        require(world.flags[i] == (cleared ? 0 : ui.mission_flags()[i]), "wrong mission counter reset");
      }
      auto &h = *world.combat().herc(world.player());
      if(killed) {
        h.health.components.internals[9] = -1;
      }
      world.flags[999] = counter;
      world.flags[10] = 3;
      world.flags[22] = 7;
      auto results = world.results();
      require(results.machines.size() == squad.members.size(), "results lost a squad member");
      require(results.machines[0].condition[22] == (killed ? 0 : 100), "pilot condition lost in handoff");
      auto bytes = write_results(results);
      require(write_results(world.results()) == bytes, "repeated results changed salvage");
      ui.finish_mission(results, world.flags);
      require(read_file(root / "results.dat") == bytes, "results.dat differs from live result");
      auto flags = read_file(root / "mission.var");
      binary_reader counters{flags};
      for(auto expected : world.flags) {
        require(counters.integer<int16_t>() == expected, "mission.var differs from live counters");
      }
      return results;
    };
    click(220, 230);
    ui.type("RETURN TEST");
    click(370, 308);
    ui.take_movies();
    ui.finish_campaign_map();
    click(590, 15);
    ui.take_movies();
    click(570, 457);
    auto first_script = write_mission_script(ui.current_mission().script);
    auto first = fly(false, 2345);
    require(ui.current_page() == shell_page::mission && ui.current_game().career.mission == 1 &&
                ui.current_game().state == 2 && ui.current_game().player.missions == 1,
            "return did not advance the campaign");
    require(ui.current_game().flags[999] == 2345, "debrief lost simulator counter");
    require(write_mission_script(ui.current_mission().script) != first_script,
            "next mission was not compiled");
    save("01-debrief");
    auto report = crc32(frame.pixels());
    click(570, 457);
    require(ui.take_action() == shell_action::none, "debrief exposes the launch button");
    click(220, 15);
    click(590, 15);
    require(crc32(frame.pixels()) != report, "mission tab retained old report instead of new briefing");
    save("02-next-briefing");
    click(570, 457);
    auto before = read_file(root / "sav/game_r.sav");
    auto script = write_mission_script(ui.current_mission().script);
    auto fatal = fly(true, 3210);
    require(ui.current_page() == shell_page::replay && ui.current_game().state == 3,
            "pilot death did not offer replay");
    require(read_file(root / "sav/game_r.sav") == before, "death overwrote pre-mission autosave");
    save("03-replay");
    click(370, 309);
    auto expected = read_save(before);
    restore_stock_order(expected);
    require(write_save(ui.current_game()) == write_save(expected),
            "replay did not restore pre-mission hangar");
    require(ui.mission_flags()[999] == 3210 && ui.mission_flags()[22] == 7,
            "replay lost the failed attempt's simulator counters");
    require(write_mission_script(ui.current_mission().script) == script, "replay rerolled mission");
    fly(true, 4567);
    click(260, 309);
    require(ui.current_page() == shell_page::main && read_save(read_file(root / "sav/game_r.sav")).state == 3,
            "declining replay did not save terminal state");
    click(220, 252);
    require(ui.current_page() == shell_page::main, "continue restarted a dead career");
    save("04-end-of-game");
    click(320, 280);
    click(400, 210);
    click(430, 351);
    fly(false, 5678);
    require(ui.current_page() == shell_page::main && ui.current_game().career.stage == 0,
            "training return did not reach main menu");
    require(read_save(read_file(root / "sav/game_r.sav")).state == 3, "training replaced campaign autosave");
    save("05-training-return");
    std::cout
        << "Live results, next briefing, death, replay counters, terminal save and training return pass\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
