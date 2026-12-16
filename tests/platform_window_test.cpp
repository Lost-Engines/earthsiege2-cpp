#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "platform/viewport.h"
#include "platform/window.h"
namespace es = earthsiege2;
namespace {
void require(bool condition, char const *message) {
  if(!condition) throw std::runtime_error{message};
}
void drain(es::window &display) {
  es::window_event event;
  while(display.poll(event)) {}
}
void pixels(es::window &display, int cw, int ch) {
  std::vector<uint32_t> source(static_cast<size_t>(cw) * ch);
  for(int y{0}; y < ch; ++y) {
    for(int x{0}; x < cw; ++x) {
      source[static_cast<size_t>(y) * cw + x] = 0xff000000u | static_cast<uint32_t>((x * 17 + y * 3) & 255) << 16 |
          static_cast<uint32_t>((y * 11 + x * 5) & 255) << 8 | static_cast<uint32_t>((x ^ y) & 255);
    }
  }
  display.draw_rgba(source, cw, ch);
  int width{0};
  int height{0};
  glfwGetFramebufferSize(display.native_handle(), &width, &height);
  auto const area{es::viewport::fit(width, height, cw, ch)};
  std::vector<uint8_t> actual(static_cast<size_t>(width) * height * 4);
  glReadBuffer(GL_BACK);
  glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, actual.data());
  require(glGetError() == GL_NO_ERROR, "OpenGL readback");
  for(int y{0}; y < height; ++y) {
    for(int x{0}; x < width; ++x) {
      uint32_t expected{0};
      if(x >= area.x && x < area.x + area.width && y >= area.y && y < area.y + area.height) {
        int const sx{(x - area.x) * cw / area.width};
        int const sy{(y - area.y) * ch / area.height};
        expected = source[static_cast<size_t>(sy) * cw + sx];
      }
      auto const offset{(static_cast<size_t>(height - 1 - y) * width + x) * 4};
      if(actual[offset] != static_cast<uint8_t>(expected >> 16) || actual[offset + 1] != static_cast<uint8_t>(expected >> 8) ||
          actual[offset + 2] != static_cast<uint8_t>(expected)) {
        std::cerr << "Canvas " << cw << 'x' << ch << ", output " << width << 'x' << height
                  << ", pixel " << x << ',' << y << ": expected " << std::hex << expected
                  << ", actual " << static_cast<unsigned int>(actual[offset]) << ','
                  << static_cast<unsigned int>(actual[offset + 1]) << ',' << static_cast<unsigned int>(actual[offset + 2]) << '\n';
        throw std::runtime_error{"presented pixels differ from the original framebuffer"};
      }
    }
  }
}
} // anonymous namespace
int main() try {
  es::window display{1, false};
  auto *handle{display.native_handle()};
  require(handle != nullptr, "expected a real GLFW window");
  glfwSwapInterval(0);
  glfwSetWindowSize(handle, 1500, 1000);
  glfwFocusWindow(handle);
  for(unsigned int i{0}; i < 10; ++i) {
    glfwPollEvents();
    es::sleep_ms(5);
  }
  pixels(display, 640, 480);
  for(auto size : {std::array{1297, 1023}, std::array{700, 500}, std::array{1500, 1000}}) {
    glfwSetWindowSize(handle, size[0], size[1]);
    for(unsigned int i{0}; i < 10; ++i) {
      glfwPollEvents();
      es::sleep_ms(5);
    }
    pixels(display, 640, 480);
  }
  pixels(display, 320, 200);
  pixels(display, 640, 480);
  drain(display);
  display.move_pointer(137, 219);
  glfwPollEvents();
  require(display.pointer_position() == std::array{137, 219}, "logical cursor warp coordinates");
  auto expected_click = std::array{137, 219};
  if(glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) {
    double px{0.0};
    double py{0.0};
    int ww{0};
    int wh{0};
    int bw{0};
    int bh{0};
    glfwGetCursorPos(handle, &px, &py);
    glfwGetWindowSize(handle, &ww, &wh);
    glfwGetFramebufferSize(handle, &bw, &bh);
    require(es::viewport::fit(bw, bh).logical(px, py, ww, wh, bw, bh) == std::array{137, 219},
            "desktop cursor did not move to the logical pixel");
    auto callback{glfwSetCursorPosCallback(handle, nullptr)};
    auto const outside{es::viewport::fit(bw, bh).cursor(22, 33, ww, wh, bw, bh)};
    glfwSetCursorPos(handle, outside[0], outside[1]);
    require(display.pointer_position() == std::array{22, 33}, "coalesced motion retained a stale warp target");
    glfwSetCursorPosCallback(handle, callback);
    display.move_pointer(137, 219);
  }
  drain(display);
  auto key{glfwSetKeyCallback(handle, nullptr)};
  glfwSetKeyCallback(handle, key);
  require(key != nullptr, "registered key callback");
  key(handle, GLFW_KEY_D, 0, GLFW_PRESS, GLFW_MOD_CONTROL | GLFW_MOD_ALT);
  es::window_event event;
  require(display.poll(event) && event.type == es::event_type::key_down && event.key == GLFW_KEY_D && event.modifiers == (GLFW_MOD_CONTROL | GLFW_MOD_ALT), "GLFW key dispatch");
  require(display.keyboard()[GLFW_KEY_D], "GLFW held-key state");
  auto text{glfwSetCharCallback(handle, nullptr)};
  glfwSetCharCallback(handle, text);
  text(handle, 0x00f6);
  require(display.poll(event) && event.type == es::event_type::text && event.text == "\xc3\xb6", "UTF-8 text dispatch");
  auto button{glfwSetMouseButtonCallback(handle, nullptr)};
  glfwSetMouseButtonCallback(handle, button);
  if(glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
    // Keyboard focus can move the logical pointer. A mouse button still
    // belongs to the real cursor, which the compositor can leave elsewhere.
    double px{0.0}, py{0.0};
    int ww{0}, wh{0}, bw{0}, bh{0};
    glfwGetCursorPos(handle, &px, &py);
    glfwGetWindowSize(handle, &ww, &wh);
    glfwGetFramebufferSize(handle, &bw, &bh);
    expected_click = es::viewport::fit(bw, bh).logical(px, py, ww, wh, bw, bh);
  }
  button(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
  button(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
  button(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
  button(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
  require(display.poll(event) && event.type == es::event_type::button_down && event.clicks == 1 &&
              std::array{event.x, event.y} == expected_click, "mouse coordinates and initial click");
  require(display.poll(event) && event.type == es::event_type::button_up && event.clicks == 1, "initial release");
  require(display.poll(event) && event.clicks == 2, "double-click press");
  require(display.poll(event) && event.type == es::event_type::button_up && event.clicks == 2, "double-click release");
  display.capture_mouse(true);
  require(glfwGetInputMode(handle, GLFW_CURSOR) == GLFW_CURSOR_DISABLED, "mouse capture");
  drain(display);
  auto motion{glfwSetCursorPosCallback(handle, nullptr)};
  glfwSetCursorPosCallback(handle, motion);
  double x{0.0};
  double y{0.0};
  glfwGetCursorPos(handle, &x, &y);
  motion(handle, x + 6, y - 4);
  require(display.poll(event) && event.type == es::event_type::motion && event.dx == 3 && event.dy == -2,
          "captured movement retains logical canvas scale");
  // Two subpixel movements must add up, rather than disappearing at larger scales.
  motion(handle, x + 7, y - 4);
  require(display.poll(event) && event.dx == 0, "fractional relative motion");
  motion(handle, x + 8, y - 4);
  require(display.poll(event) && event.dx == 1, "fractional relative motion accumulation");
  auto focus{glfwSetWindowFocusCallback(handle, nullptr)};
  glfwSetWindowFocusCallback(handle, focus);
  focus(handle, GLFW_FALSE);
  require(glfwGetInputMode(handle, GLFW_CURSOR) == GLFW_CURSOR_NORMAL && !display.keyboard()[GLFW_KEY_D], "focus loss releases capture and keys");
  // Destroying another window must not terminate this window's shared GLFW context.
  {
    es::window other{1, false};
    require(other.native_handle() != nullptr, "second GLFW context owner");
  }
  pixels(display, 640, 480);
  std::cout << "Real GLFW presentation pixels, canvas switches, cursor mapping, text, buttons and focus pass\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
