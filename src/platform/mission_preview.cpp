#include "mission_preview.h"
#include <algorithm>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {

auto preview_mission(window &display, resource_store const &resources, mission_script const &script,
                     std::span<squad_member const> squad, unsigned int frames,
                     std::filesystem::path const &screenshot)->bool {
  scene_loader loader{resources};
  auto scene{loader.load(script, squad)};
  scene_renderer renderer{resources, scene};
  scene_view view;
  view.projection = {9, 256, 256, {320, 240}};
  view.bounds = {0, 0, 639, 479};
  if(!scene.groups.empty()) {
    auto const &group{scene.groups[0]};
    view.position = group.position;
    view.angles = {-4096, 0, group.heading};
    view.position[2] = scene.ground.height_at(view.position[0], view.position[1]);
    auto const offset{rotate_vector({0, -6000, 4000}, rotation_transform({0, 0, group.heading}))};
    for(size_t i{0}; i < 3; ++i) {
      view.position[i] += offset[i];
    }
  }
  framebuffer frame;
  display.title("Earthsiege 2 C++ - mission inspection: WASD move, Q/E height, drag to look, Esc exits");
  bool running{true};
  bool captured{false};
  bool closed{false};
  unsigned int rendered{0};
  auto previous{ticks()};
  scene_render_counts counts;
  while(running) {
    window_event event;
    while(display.poll(event)) {
      if(event.type == event_type::close) {
        running = false;
        closed = true;
      }
      if(event.type == event_type::key_down && event.key == GLFW_KEY_ESCAPE) {
        running = false;
      }
      if(event.type == event_type::button_down && event.button == GLFW_MOUSE_BUTTON_RIGHT) {
        captured = true;
        display.capture_mouse(true);
      }
      if(event.type == event_type::button_up && event.button == GLFW_MOUSE_BUTTON_RIGHT) {
        captured = false;
        display.capture_mouse(false);
      }
      if(event.type == event_type::focus && event.focused == false && captured) {
        captured = false;
        display.capture_mouse(false);
      }
      if(event.type == event_type::motion && captured) {
        view.angles[2] = wrap_word(view.angles[2] - event.dx * 32);
        view.angles[0] =
            static_cast<int16_t>(std::clamp<int>(view.angles[0] - event.dy * 32, -16000, 16000));
      }
    }
    auto const now{ticks()};
    auto const elapsed{std::min<uint64_t>(now - previous, 100)};
    previous = now;
    auto const *keys{display.keyboard().data()};
    int const speed{static_cast<int>(elapsed) * (keys[GLFW_KEY_LEFT_SHIFT] ? 40 : 8)};
    vec3<int32_t> movement{(keys[GLFW_KEY_D] - keys[GLFW_KEY_A]) * speed,
                           (keys[GLFW_KEY_W] - keys[GLFW_KEY_S]) * speed,
                           (keys[GLFW_KEY_E] - keys[GLFW_KEY_Q]) * speed};
    movement = rotate_vector(movement, rotation_transform({0, 0, view.angles[2]}));
    for(size_t i{0}; i < 3; ++i) {
      view.position[i] += movement[i];
    }
    counts = renderer.draw(frame, scene, view);
    display.present(frame, renderer.colours());
    if(frames && ++rendered >= frames) {
      running = false;
    }
    sleep_ms(10);
  }
  if(captured) {
    display.capture_mouse(false);
  }
  if(!screenshot.empty()) {
    frame.save(screenshot, renderer.colours());
  }
  std::cout << scene.actors.size() << " assembled actors; last frame: " << counts.cells << " terrain cells, "
            << counts.terrain_polygons << " ground polygons, " << counts.objects << " object draws\n";
  return !closed;
}
void preview_mission(resource_store const &resources, mission_script const &script,
                     std::span<squad_member const> squad, unsigned int scale, unsigned int frames,
                     std::filesystem::path const &screenshot) {
  window display{scale};
  preview_mission(display, resources, script, squad, frames, screenshot);
}

} // namespace earthsiege2
