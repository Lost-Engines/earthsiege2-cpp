#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <GLFW/glfw3.h>
#include "host.h"
#include "render/framebuffer.h"
namespace earthsiege2 {
enum class event_type {
  close,
  focus,
  key_down,
  key_up,
  text,
  motion,
  button_down,
  button_up
};
struct window_event {
  event_type type{};
  int key{GLFW_KEY_UNKNOWN};
  int modifiers{0};
  int button{0};
  int x{0};
  int y{0};
  int dx{0};
  int dy{0};
  int clicks{0};
  bool repeat{false};
  bool focused{false};
  std::string text;
};
class glfw_context {
public:
  glfw_context();
  ~glfw_context();
  glfw_context(glfw_context const &) = delete;
  auto operator=(glfw_context const &)->glfw_context & = delete;
};
class window {
private:
  std::unique_ptr<glfw_context> context;
  std::unique_ptr<GLFWwindow, decltype(&glfwDestroyWindow)> handle{nullptr, glfwDestroyWindow};
  unsigned int texture{0};
  int pixel_width{640};
  int pixel_height{480};
  int texture_width{0};
  int texture_height{0};
  int drawable_width{0};
  int drawable_height{0};
  bool captured{false};
  bool active{true};
  bool motion_valid{false};
  bool pointer_override{false};
  std::array<double, 2> motion_remainder{};
  std::array<double, 2> previous_motion{};
  std::array<int, 2> pointer{320, 240};
  std::array<uint8_t, GLFW_KEY_LAST + 1> keys{};
  std::deque<window_event> events;
  std::vector<uint32_t> display;
  std::vector<std::array<uint8_t, 4>> texture_pixels;
  struct click_state {
    uint64_t time{0};
    std::array<int, 2> position{};
    int count{0};
  };
  std::array<click_state, GLFW_MOUSE_BUTTON_LAST + 1> clicks{};
  static auto self(GLFWwindow *handle)->window &;
  auto logical_position(double x, double y) const->std::array<int, 2>;
  void cursor_moved(double x, double y);
  void mouse_button(int button, int action, int modifiers);

public:
  explicit window(unsigned int scale = 0, bool headless = headless_mode());
  ~window();
  window(window const &) = delete;
  auto operator=(window const &)->window & = delete;
  void present(framebuffer const &frame, palette const &colours);
  void draw_rgba(std::span<uint32_t const> pixels, int width = 640, int height = 480);
  void present_rgba(std::span<uint32_t const> pixels, int width = 640, int height = 480);
  auto poll(window_event &event)->bool;
  void post_event(window_event event);
  auto keyboard() const->std::span<uint8_t const, GLFW_KEY_LAST + 1>;
  auto pointer_position() const->std::array<int, 2>;
  void title(std::string_view value);
  void capture_mouse(bool captured);
  void move_pointer(int x, int y);
  auto native_handle() const->GLFWwindow *;
};
} // namespace earthsiege2
