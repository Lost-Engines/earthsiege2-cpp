#pragma once
#include "render/framebuffer.h"
#include <SDL.h>
#include <array>
#include <memory>
#include <string_view>
#include <vector>

namespace earthsiege2 {

class sdl_context {
public:
  sdl_context();
  ~sdl_context();
  sdl_context(sdl_context const &) = delete;
  auto operator=(sdl_context const &) -> sdl_context & = delete;
};

class window {
private:
  sdl_context context;
  std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> handle{nullptr, SDL_DestroyWindow};
  std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer{nullptr, SDL_DestroyRenderer};
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture{nullptr, SDL_DestroyTexture};
  std::vector<uint32_t> display;
  int pixel_width{};
  int pixel_height{};
  void resize_canvas(int width, int height);

public:
  explicit window(unsigned int scale = 0);
  void present(framebuffer const &frame, palette const &colours);
  void present_rgba(std::span<uint32_t const> pixels, int width = 640, int height = 480);
  auto poll(SDL_Event &event) -> bool;
  auto pointer_position() const -> std::array<int, 2>;
  void title(std::string_view value);
  void capture_mouse(bool captured);
  void move_pointer(int x,int y);
};

} // namespace earthsiege2
