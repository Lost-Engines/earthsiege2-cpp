#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/mission_visuals.h"
using earthsiege2::actor_pool;
using earthsiege2::aim_angles;
using earthsiege2::binary_reader;
using earthsiege2::combat_event;
using earthsiege2::combat_event_kind;
using earthsiege2::combat_events;
using earthsiege2::combat_kind;
using earthsiege2::compile_mission;
using earthsiege2::effect_visual;
using earthsiege2::framebuffer;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_effects;
using earthsiege2::mission_runtime;
using earthsiege2::mission_visuals;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::scene_view;
using earthsiege2::vec3;
namespace {
void require(bool b, std::string const &why) {
  if(!b) {
    throw std::runtime_error{why};
  }
}
struct sink : combat_events {
  std::vector<combat_event> entries;
  void emit(combat_event const &e) override {
    entries.push_back(e);
  }
};
auto count(mission_effects const &e, actor_pool p)->size_t {
  size_t result{};
  for(auto id = e.oldest(p); id; id = e.newer(p, *id)) {
    ++result;
  }
  return result;
}
void step(mission_effects &e, actor_pool p) {
  for(auto id = e.oldest(p); id; id = e.newer(p, *id)) {
    if(e.tick(p, *id)) {
      e.defer_remove(p, *id);
  }
    }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc < 3) {
      throw std::runtime_error{"expected game data and squad fixture"};
    }
    resource_store r{argv[1]};
    auto data = read_file(argv[2]);
    binary_reader f{data};
    f.take(8);
    f.take(f.integer<uint32_t>());
    auto squad = read_squad(f.take(f.integer<uint32_t>()));
    mission_compile_state state;
    auto compiled = compile_mission(read_mission_source(r.read("msn/train8.msn", program::shell)),
                                    r.read("msn/train8.eng", program::shell), state);
    scene_loader loader{r};
    auto scene = loader.load(compiled.script, squad.members);
    scene_renderer renderer{r, scene};
    auto rigs = renderer.rigs(scene);
    mission_runtime world{r, compiled.script, scene, rigs, squad.members, state.flags, [&](size_t id){
                            return renderer.replace_model(scene, id);
                          }};
    auto player = world.player();
    auto p = scene.actors[player].position;
    p[2] += 500;
    sink events;
    mission_effects effects{r, scene, world.combat(), events, false};
    effects.context(450, p);
    auto random = scene.random.snapshot();
    for(int i = 0; i < 50; ++i) {
      effects.impact(7, p);
    }
    require(count(effects, actor_pool::explosions) == 40 && !effects.available(), "explosion pool capacity");
    require(effects.lights().size() == 3, "effect light handle cap");
    require(scene.random.snapshot().words == random.words, "effect sound consumed simulation RNG");
    for(int tick = 0; tick < 100 && effects.oldest(actor_pool::explosions); ++tick) {
      step(effects, actor_pool::explosions);
      effects.flush();
    }
    require(effects.available() && !effects.oldest(actor_pool::explosions), "explosion lifecycle");
    require(effects.lights().size() == 3, "last flash did not survive explosion deletion");
    effects.flush();
    require(effects.lights().empty(), "light deletion did not follow next draw");
    for(int i = 0; i < 80; ++i) {
      effects.handle({combat_event_kind::debris, int(player), -1, 2, p});
    }
    require(count(effects, actor_pool::debris) == 150, "debris capacity");
    for(int tick = 0; tick < 1000 && effects.oldest(actor_pool::debris); ++tick) {
      step(effects, actor_pool::debris);
      step(effects, actor_pool::explosions);
      effects.flush();
    }
    require(!effects.oldest(actor_pool::debris), "debris never settled/burst");
    combat_event fire{combat_event_kind::fire, int(player), -1, 2, p};
    fire.local = vec3<int16_t>{300, 200, 500};
    for(int i = 0; i < 11; ++i) {
      effects.handle(fire);
    }
    require(count(effects, actor_pool::fire) == 10, "fire eviction cap");
    auto first = effects.visuals();
    auto current = std::ranges::find(first, 8, &effect_visual::pool)->placement.translation;
    scene.actors[player].position[0] += 1200;
    step(effects, actor_pool::fire);
    auto moved = effects.visuals();
    require(std::ranges::find(moved, 8, &effect_visual::pool)->placement.translation[0] == current[0] + 1200,
            "fire detached from moving owner");
    effects.handle({combat_event_kind::release_fires, int(player)});
    require(count(effects, actor_pool::fire) == 10,
            "owner fires must survive until deferred removal");
    for(auto const &e : effects.snapshots()) {
      if(e.pool == 8) {
        require(e.pending, "owner fire was not queued for removal");
    }
      }
    effects.flush();
    require(count(effects, actor_pool::fire) == 0, "owner fire release");
    require(std::ranges::any_of(
                events.entries,
                [](auto const &e){ return e.kind == combat_event_kind::sound_stop && e.value == 51; }),
            "fire loop not stopped");
    mission_effects moon{r, scene, world.combat(), events, true};
    moon.context(81, p);
    moon.handle(fire);
    auto filtered = moon.snapshots();
    require(filtered.size() == 1 && filtered[0].pending && filtered[0].tag == 0,
            "Moon fire must occupy its slot until deferred removal");
    moon.flush();
    require(!moon.oldest(actor_pool::fire), "HERC fire on Moon after flush");
    fire.value = 1;
    moon.handle(fire);
    require(count(moon, actor_pool::fire) == 1, "Moon allowed fire absent");
    auto v = moon.visuals();
    require(v[0].frame == 1, "fire constructor did not tick animation");
    // Destroy an actual loaded HERC and draw all its pieces using their authored banks.
    size_t enemy = player;
    for(auto const &u : world.combat().ordered_units()) {
      if(u.id != int(player) && u.kind == combat_kind::herc && !u.waiting) {
        enemy = u.id;
        break;
      }
    }
    require(enemy != player, "no target HERC");
    auto &target = scene.actors[enemy];
    target.waiting = false;
    target.position = scene.actors[player].position;
    target.position[1] += 6000;
    world.motion().place(enemy, target.position);
    auto h = world.combat().herc(enemy);
    h->health.shields.front = h->health.shields.rear = 0;
    world.effects().context(81, target.position, 2, 1);
    for(size_t i = 0; i < h->mounts.size(); ++i) {
      if(h->weapons[i].id && h->weapons[i].id != 27) {
        world.combat().damage(enemy, 19 + h->mounts[i].slot, 10000);
    }
      }
    auto thrown = world.effects().visuals();
    require(std::ranges::any_of(
                thrown, [](auto const &v){ return v.bank == "dba/wpntex.dba" && v.detail_bias == 2; }),
            "thrown weapons did not retain HERC detail at creation");
    world.effects().context(81, target.position, 2, 4);
    for(auto const &v : world.effects().visuals()) {
      if(v.bank == "dba/wpntex.dba") {
        require(v.detail_bias == 2, "changing detail rewrote existing debris");
    }
      }
    world.combat().damage(enemy, 0, 30000);
    require(world.effects().oldest(actor_pool::debris).has_value(), "destruction did not spawn debris");
    scene_view view;
    view.position = target.position;
    view.position[0] += 7000;
    view.position[1] -= 16000;
    view.position[2] += 5000;
    auto look = target.position;
    look[2] += 1300;
    view.angles = aim_angles(view.position, look);
    view.projection = {9, 512, 256, {320, 240}};
    view.bounds = {0, 0, 639, 479};
    mission_visuals visuals{r};
    framebuffer image;
    for(int tick = 0; tick < 24; ++tick) {
      world.effects().context(81, view.position);
      for(auto pool : {actor_pool::explosions, actor_pool::debris, actor_pool::fire}) {
        step(world.effects(), pool);
      }
      visuals.draw(image, renderer, scene, world, view);
      if(argc > 3 && (tick == 0 || tick == 4 || tick == 12 || tick == 23)) {
        image.save(std::filesystem::path{argv[3]} / ("destruction-" + std::to_string(tick) + ".ppm"),
                   renderer.colours());
      }
    }
    std::cout << "Effect pool caps, delayed lights, debris settling, attached "
                 "fires, Moon rules, thrown "
                 "weapons and live destruction rendering pass\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
