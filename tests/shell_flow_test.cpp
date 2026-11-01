#include "resources/strings.h"
#include "shell/frontend.h"
#include <iostream>
using namespace earthsiege2;
int main(int argc, char **argv) {
  try {
    if(argc != 3)
      throw std::runtime_error{"expected data and scratch output directory"};
    resource_store resources{argv[1]};
    std::filesystem::path root{argv[2]};
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    shell_frontend ui{resources, root};
    framebuffer frame;
    auto paint = [&](std::string const &name) {
      ui.paint(frame, 0);
      frame.save(root / (name + ".ppm"), ui.colours());
    };
    auto click = [&](int x, int y, bool right = false) {
      ui.paint(frame);
      ui.move(x, y);
      ui.mouse(x, y, true, right);
      ui.paint(frame);
      ui.mouse(x, y, false, right);
      ui.paint(frame);
    };
    auto require = [](bool ok, char const *why) {
      if(!ok)
        throw std::runtime_error{why};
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
    std::cout << "Menu clicks, press cancellation, registration, saved career continuity, practice launch "
                 "and preferences pass\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
