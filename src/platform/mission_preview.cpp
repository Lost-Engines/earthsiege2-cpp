#include "mission_preview.h"
#include "render/scene_renderer.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
#include <algorithm>
#include <iostream>

namespace earthsiege2 {

auto preview_mission(window &display, resource_store const &resources, mission_script const &script,
                     std::span<squad_member const> squad, unsigned int frames,
                     std::filesystem::path const &screenshot) -> bool {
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
    for(size_t i{}; i < 3; ++i)
      view.position[i] += offset[i];
  }
  framebuffer frame;
  display.title("Earthsiege 2 C++ - mission inspection: WASD move, Q/E height, drag to look, Esc exits");
  bool running{true}, captured{}, closed{};
  unsigned int rendered{};
  auto previous{SDL_GetTicks64()};
  scene_render_counts counts;
  while(running) {
    SDL_Event event;
    while(display.poll(event)) {
      if(event.type == SDL_QUIT) {
        running = false;
        closed = true;
      }
      if(event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
        running = false;
      if(event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
        captured = true;
        display.capture_mouse(true);
      }
      if(event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_RIGHT) {
        captured = false;
        display.capture_mouse(false);
      }
      if(event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST && captured) {
        captured = false;
        display.capture_mouse(false);
      }
      if(event.type == SDL_MOUSEMOTION && captured) {
        view.angles[2] = wrap_word(view.angles[2] - event.motion.xrel * 32);
        view.angles[0] =
            static_cast<int16_t>(std::clamp<int>(view.angles[0] - event.motion.yrel * 32, -16000, 16000));
      }
    }
    auto const now{SDL_GetTicks64()}, elapsed{std::min<uint64_t>(now - previous, 100)};
    previous = now;
    auto const *keys{SDL_GetKeyboardState(nullptr)};
    int const speed{static_cast<int>(elapsed) * (keys[SDL_SCANCODE_LSHIFT] ? 40 : 8)};
    vec3<int32_t> movement{(keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A]) * speed,
                           (keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S]) * speed,
                           (keys[SDL_SCANCODE_E] - keys[SDL_SCANCODE_Q]) * speed};
    movement = rotate_vector(movement, rotation_transform({0, 0, view.angles[2]}));
    for(size_t i{}; i < 3; ++i)
      view.position[i] += movement[i];
    counts = renderer.draw(frame, scene, view);
    display.present(frame, renderer.colours());
    if(frames && ++rendered >= frames)
      running = false;
    SDL_Delay(10);
  }
  if(captured)
    display.capture_mouse(false);
  if(!screenshot.empty())
    frame.save(screenshot, renderer.colours());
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
