#include "platform/mission_window.h"
#include "simulation/mission_combat.h"
#include "simulation/model_math.h"
#include <algorithm>
#include <format>
#include <iostream>
using namespace earthsiege2;
namespace {
auto transform(binary_reader &f) -> model_transform {
  model_transform result;
  for(auto &v : result.basis)
    v = f.integer<int16_t>();
  result.type = f.integer<uint8_t>();
  result.flags = f.integer<uint8_t>();
  for(auto &v : result.translation)
    v = f.integer<int32_t>();
  return result;
}
auto point(binary_reader &f) -> vec3<int32_t> {
  vec3<int32_t> result;
  for(auto &v : result)
    v = f.integer<int32_t>();
  return result;
}
struct sound {
  uint32_t tick;
  bool position;
  int id;
  vec3<int32_t> source;
  bool departure;
  model_transform original, world;
  vec3<int32_t> original_point, world_point;
};
}
int main(int argc, char **argv) try {
  if(argc != 3)
    throw std::runtime_error{"expected resources and native sound-camera fixture"};
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader f{data, "original sound camera"};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2SVC01")
    f.fail("magic");
  auto blob = [&] { return f.take(f.integer<uint32_t>()); };
  auto script = read_mission_script(blob());
  auto squad = read_squad(blob());
  auto flag_bytes = blob();
  binary_reader flag_reader{flag_bytes};
  std::array<int16_t, 1000> flags;
  for(auto &v : flags)
    v = flag_reader.integer<int16_t>();
  flag_reader.require_end();
  auto text = read_mission_text(blob());
  auto prefs = blob();
  game_options options{};
  if(prefs.size() != options.size())
    f.fail("preferences");
  std::ranges::copy(prefs, options.begin());
  auto ticks = f.integer<uint32_t>();
  auto inputs = blob();
  auto count = f.integer<uint32_t>();
  std::vector<sound> expected;
  for(uint32_t i = 0; i < count; ++i) {
    sound row;
    row.tick = f.integer<uint32_t>();
    row.position = f.integer<uint8_t>();
    row.id = f.integer<int32_t>();
    row.source = point(f);
    row.departure = f.integer<uint8_t>();
    row.original = transform(f);
    row.world = transform(f);
    row.original_point = point(f);
    row.world_point = point(f);
    // Both recorded original views are retained. No original expectation is
    // replaced to conceal the heads-down map's stale-camera defect.
    if(transform_point(row.source, row.original) != row.original_point ||
       transform_point(row.source, row.world) != row.world_point)
      f.fail("native view-point transform");
    if(!row.departure && row.original_point != row.world_point)
      f.fail("unlabelled departure");
    expected.push_back(row);
  }
  f.require_end();
  size_t checked{}, departures{};
  binary_reader controls{inputs};
  mission_probe probe;
  probe.input = [&](uint64_t) {
    device_input d;
    d.delta = 81;
    for(auto &v : d.axes)
      v = controls.integer<int16_t>();
    d.trigger = controls.integer<uint8_t>();
    controls.integer<uint8_t>();
    d.command = controls.integer<int16_t>();
    return d;
  };
  probe.sound = [&](uint64_t tick, combat_event const &e, model_transform const &listener) {
    if(e.kind != combat_event_kind::sound && e.kind != combat_event_kind::sound_position)
      return;
    if(checked == expected.size())
      f.fail("extra sound event");
    auto const &row = expected[checked++];
    if(tick != row.tick || (e.kind == combat_event_kind::sound_position) != row.position ||
       e.value != row.id || e.position != row.source)
      f.fail(std::format("sound event {} at tick {}: expected tick {} / id {}, got id {}",
                         checked, tick, row.tick, row.id, e.value));
    if(listener.basis != row.world.basis || listener.translation != row.world.translation ||
       listener.type != row.world.type)
      f.fail(std::format("tick {} sound {}: world listener transform differs", tick, e.value));
    auto p = transform_point(e.position, listener);
    if(p != row.world_point)
      f.fail(std::format("tick {} sound {} listener: expected {},{},{} got {},{},{}",
                         tick, e.value, row.world_point[0], row.world_point[1], row.world_point[2], p[0], p[1], p[2]));
    departures += row.departure;
  };
  sdl_context sdl;
  window display{1};
  play_mission(display, resources, script, squad.members, flags, ticks, {}, nullptr,
               options, {}, text, false, 0, nullptr, &probe);
  controls.require_end();
  if(checked != expected.size())
    f.fail("missing original sound event");
  std::cout << checked << " original sound events and world-view placements; " << departures
            << " documented map-camera repair\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
