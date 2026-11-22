#include <cstdlib>
#include <iostream>
#include "resources/strings.h"
#include "shell/frontend.h"
using earthsiege2::framebuffer;
using earthsiege2::hangar_art;
using earthsiege2::resource_store;
using earthsiege2::shell_action;
using earthsiege2::shell_frontend;
using earthsiege2::shell_page;
using earthsiege2::write_mission_script;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected data and scratch output directory"};
    }
    resource_store resources{argv[1]};
    std::filesystem::path root{argv[2]};
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    shell_frontend ui{resources, root};
    framebuffer frame;
    auto paint = [&](std::string const &name){
      ui.paint(frame, 0);
      frame.save(root / (name + ".ppm"), ui.colours());
    };
    auto click = [&](int x, int y, bool right = false){
      ui.paint(frame);
      ui.move(x, y);
      ui.mouse(x, y, true, right);
      ui.paint(frame);
      ui.mouse(x, y, false, right);
      ui.paint(frame);
    };
    auto require = [](bool ok, char const *why){
      if(!ok) {
        throw std::runtime_error{why};
      }
    };
    paint("main");
    ui.mouse(220, 230, true);
    ui.move(10, 10);
    ui.mouse(220, 230, false);
    require(ui.current_page() == shell_page::main, "dragging off did not cancel press");
    click(220, 230);
    require(ui.current_page() == shell_page::registration, "registration navigation");
    paint("registration-empty");
    ui.type("reference");
    paint("registration");
    click(260, 274);
    click(370, 308);
    require(ui.current_page() == shell_page::mission && ui.current_game().player.name == "REFERENCE" &&
                ui.current_game().player.skill == 1,
            "career launch");
    auto initial = write_mission_script(ui.current_mission().script);
    auto initial_text = ui.current_mission().text;
    paint("campaign-map");
    auto films = ui.take_movies();
    require(films.size() == 2 && films[0].id == 0x46 && films[1].id == 0x4b && films[1].location,
            "campaign introduction queue");
    ui.finish_campaign_map();
    click(590, 15);
    films = ui.take_movies();
    require(films.size() == 1 && films[0].id == ui.current_game().career.movie, "briefing film queue");
    click(220, 15);
    require(ui.current_page() == shell_page::weapons, "weapons navigation");
    paint("weapons");
    auto weapon = ui.current_game().hangar[0]->mounts[0]->weapon;
    auto held = ui.current_game().inventory[weapon].units.size();
    click(393, 454);
    paint("hardpoint");
    click(500, 435);
    require(!ui.current_game().hangar[0]->mounts[0] &&
                ui.current_game().inventory[weapon].units.size() == held + 1,
            "unfitting lost the weapon");
    hangar_art pictures{resources};
    for(size_t i = 0; i < pictures.weapons.size(); ++i) {
      if(pictures.weapons[i].id == weapon) {
        click(i < 13 ? 300 : 500, 266 + 13 * int(i < 13 ? i : i - 13));
    }
      }
    require(ui.current_game().hangar[0]->mounts[0] &&
                ui.current_game().hangar[0]->mounts[0]->weapon == weapon &&
                ui.current_game().inventory[weapon].units.size() == held,
            "refitting did not conserve stock");
    click(520, 15);
    paint("crew");
    click(500, 150);
    click(100, 382);
    require(ui.current_game().player.bay == 1, "player bay assignment");
    click(100, 368);
    require(ui.current_game().player.bay == 0, "player bay reassignment");
    click(500, 235);
    click(450, 95);
    click(100, 382);
    auto const &g = ui.current_game();
    require(g.roster[g.members[0]].position == 1 && g.roster[g.members[0]].bay == 1,
            "squad portrait assignment");
    paint("crew-assigned");
    click(290, 15);
    paint("repair");
    click(350, 355);
    paint("internals");
    click(360, 15);
    click(100, 435);
    paint("build");
    auto build_budget = ui.current_game().salvage;
    click(500, 445);
    require(ui.current_game().hangar[5] && ui.current_game().hangar[5]->progress == 0 &&
                ui.current_game().salvage < build_budget,
            "chassis order");
    paint("building");
    click(370, 445);
    click(370, 312);
    require(!ui.current_game().hangar[5] && ui.current_game().salvage == build_budget,
            "untouched chassis refund");
    click(440, 15);
    paint("armory");
    auto salvage = ui.current_game().salvage;
    auto stock = ui.current_game().inventory[1].units.size();
    click(510, 410);
    paint("scrap");
    click(250, 312);
    require(ui.current_game().salvage == salvage && ui.current_game().inventory[1].units.size() == stock,
            "scrap cancel changed inventory");
    click(510, 410);
    click(370, 312);
    require(ui.current_game().inventory[1].units.empty() &&
                (stock == 0 || ui.current_game().salvage > salvage),
            "weapon scrap did not settle");
    click(520, 15);
    click(500, 235);
    click(100, 368);
    require(ui.current_game().player.bay == -1, "taking the player bay did not unassign it");
    click(590, 15);
    click(570, 457);
    require(ui.take_action() == shell_action::none, "unassigned player was allowed to launch");
    paint("launch-refusal");
    click(320, 180);
    click(50, 15);
    click(220, 252);
    require(ui.current_game().player.bay == -1, "saving an unassigned player changed the crew");
    click(520, 15);
    click(500, 150);
    click(100, 368);
    require(ui.current_game().player.bay == 0, "could not reassign player after resume");
    click(590, 15);
    paint("briefing");
    click(400, 457);
    paint("intelligence");
    click(200, 457);
    paint("objectives");
    click(570, 457);
    require(ui.take_action() == shell_action::mission, "mission launch action");
    click(50, 15);
    require(ui.current_page() == shell_page::main, "main menu tab");
    click(220, 275);
    require(ui.current_page() == shell_page::saves, "save screen");
    paint("saves-empty");
    click(200, 180);
    click(180, 365);
    ui.type("CHECK");
    paint("save-rename");
    click(375, 310);
    require(std::filesystem::exists(root / "sav/game_0.sav"), "save not written");
    paint("saves-written");
    click(180, 385);
    require(ui.current_page() == shell_page::mission, "slot restore");
    require(write_mission_script(ui.current_mission().script) == initial &&
                ui.current_mission().text == initial_text,
            "restoring rerolled or lost mission");
    shell_frontend restarted{resources, root};
    restarted.paint(frame);
    restarted.mouse(220, 252, true);
    restarted.mouse(220, 252, false);
    require(restarted.current_page() == shell_page::mission &&
                write_mission_script(restarted.current_mission().script) == initial,
            "restart resume");
    click(50, 15);
    click(400, 210);
    require(ui.current_page() == shell_page::practice, "practice navigation");
    paint("practice");
    click(150, 274);
    paint("escort");
    click(430, 351);
    require(ui.take_action() == shell_action::mission && ui.current_game().career.stage == 0 &&
                ui.current_game().career.mission == 5,
            "practice handoff");
    click(220, 350);
    click(400, 230);
    require(ui.current_page() == shell_page::preferences, "preferences navigation");
    paint("preferences");
    click(306, 215);
    click(470, 365);
    require(std::filesystem::exists(root / "prefs.cfg"), "preferences save");
    std::cout << "Menus, crew, equipment, repair/build/stock screens, launch refusal, saved career "
                 "continuity, practice "
                 "and preferences pass\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
