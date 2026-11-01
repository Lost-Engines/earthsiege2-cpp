#include "window.h"
#include <algorithm>
#include <stdexcept>
#include <string>

namespace earthsiege2 {

sdl_context::sdl_context() {
  if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0)
    throw std::runtime_error{SDL_GetError()};
}

sdl_context::~sdl_context() {
  SDL_Quit();
}

window::window(unsigned int scale) {
  /// Fit the original 640 by 480 square-pixel canvas using an integer window scale.
  if(!scale) {
    SDL_Rect usable{};
    scale =
        SDL_GetDisplayUsableBounds(0, &usable) == 0
            ? static_cast<unsigned int>(std::max(1, std::min((usable.w - 64) / 640, (usable.h - 64) / 480)))
            : 1;
  }
  scale = std::clamp(scale, 1u, 16u);
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  handle.reset(SDL_CreateWindow("Earthsiege 2 C++", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                640 * scale, 480 * scale, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI));
  if(!handle)
    throw std::runtime_error{SDL_GetError()};
  SDL_SetWindowMinimumSize(handle.get(), 640, 480);
  renderer.reset(SDL_CreateRenderer(handle.get(), -1, SDL_RENDERER_SOFTWARE));
  if(!renderer)
    throw std::runtime_error{SDL_GetError()};
  SDL_RenderSetIntegerScale(renderer.get(), SDL_TRUE);
}

void window::resize_canvas(int width, int height) {
  if(width != pixel_width || height != pixel_height) {
    pixel_width = width;
    pixel_height = height;
    SDL_RenderSetLogicalSize(renderer.get(), pixel_width, pixel_height);
    texture.reset(SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                    pixel_width, pixel_height));
    if(!texture)
      throw std::runtime_error{SDL_GetError()};
    display.resize(static_cast<size_t>(pixel_width) * pixel_height);
  }
}

void window::present(framebuffer const &frame, palette const &colours) {
  resize_canvas(frame.width(), frame.height());
  auto const pixels{frame.pixels()};
  for(size_t i{}; i < pixels.size(); ++i)
    display[i] = colours.colours[pixels[i]];
  present_rgba(display, pixel_width, pixel_height);
}

void window::present_rgba(std::span<uint32_t const> pixels, int width, int height) {
  if(pixels.size() != size_t(width) * height)
    throw std::runtime_error{"invalid display canvas"};
  resize_canvas(width, height);
  if(SDL_UpdateTexture(texture.get(), nullptr, pixels.data(), pixel_width * sizeof(uint32_t)) != 0)
    throw std::runtime_error{SDL_GetError()};
  SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255);
  SDL_RenderClear(renderer.get());
  SDL_RenderCopy(renderer.get(), texture.get(), nullptr, nullptr);
  SDL_RenderPresent(renderer.get());
}

auto window::poll(SDL_Event &event) -> bool {
  return SDL_PollEvent(&event) != 0;
}

auto window::pointer_position() const -> std::array<int, 2> {
  int x{}, y{};
  float logical_x{}, logical_y{};
  SDL_GetMouseState(&x, &y);
  SDL_RenderWindowToLogical(renderer.get(), x, y, &logical_x, &logical_y);
  return {static_cast<int>(logical_x), static_cast<int>(logical_y)};
}

void window::title(std::string_view value) {
  SDL_SetWindowTitle(handle.get(), std::string{value}.c_str());
}

void window::move_pointer(int x,int y) {
  int window_x{},window_y{};
  SDL_RenderLogicalToWindow(renderer.get(),float(x),float(y),&window_x,&window_y);
  SDL_WarpMouseInWindow(handle.get(),window_x,window_y);
}

void window::capture_mouse(bool captured) {
  if(SDL_SetRelativeMouseMode(captured ? SDL_TRUE : SDL_FALSE) != 0)
    throw std::runtime_error{SDL_GetError()};
}

} // namespace earthsiege2
