#include "window.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#ifdef _WIN32
#include <GL/glext.h>
#endif
#include "viewport.h"
namespace earthsiege2 {
namespace {
unsigned int contexts{0};
auto utf8(unsigned int character)->std::string {
  if(character > 0x10ffff || (character >= 0xd800 && character <= 0xdfff)) return {};
  std::string result;
  if(character < 0x80) {
    result += static_cast<char>(character);
  } else {
    if(character < 0x800) {
      result += static_cast<char>(0xc0 | (character >> 6));
    } else {
      if(character < 0x10000) {
        result += static_cast<char>(0xe0 | (character >> 12));
      } else {
        result += static_cast<char>(0xf0 | (character >> 18));
        result += static_cast<char>(0x80 | ((character >> 12) & 63));
      }
      result += static_cast<char>(0x80 | ((character >> 6) & 63));
    }
    result += static_cast<char>(0x80 | (character & 63));
  }
  return result;
}
} // anonymous namespace

glfw_context::glfw_context() {
  if(!contexts) {
    glfwSetErrorCallback([](int code, char const *message){
      std::cerr << "GLFW " << code << ": " << message << '\n';
    });
    glfwInitHint(GLFW_JOYSTICK_HAT_BUTTONS, GLFW_FALSE);
    if(!glfwInit()) throw std::runtime_error{"cannot initialise GLFW"};
  }
  ++contexts;
}
glfw_context::~glfw_context() {
  if(!--contexts) glfwTerminate();
}
auto window::self(GLFWwindow *handle)->window & {
  return *static_cast<window *>(glfwGetWindowUserPointer(handle));
}

window::window(unsigned int scale, bool headless) {
  if(headless) return;
  context = std::make_unique<glfw_context>();
  bool const automatic{scale == 0};
  bool const compositor{automatic && glfwGetPlatform() == GLFW_PLATFORM_WAYLAND};
  glfwDefaultWindowHints();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
  glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
  glfwWindowHint(GLFW_MAXIMIZED, compositor ? GLFW_TRUE : GLFW_FALSE);
  scale = std::clamp(scale ? scale : 1u, 1u, 16u);
  handle.reset(glfwCreateWindow(static_cast<int>(640 * scale), static_cast<int>(480 * scale), "Earthsiege 2 C++", nullptr, nullptr));
  if(!handle) throw std::runtime_error{"cannot create the Earthsiege 2 window"};
  glfwSetWindowSizeLimits(handle.get(), 640, 480, GLFW_DONT_CARE, GLFW_DONT_CARE);
  if(automatic && !compositor) {
    if(auto *monitor{glfwGetPrimaryMonitor()}) {
      int x{0};
      int y{0};
      int width{0};
      int height{0};
      int left{0};
      int top{0};
      int right{0};
      int bottom{0};
      glfwGetMonitorWorkarea(monitor, &x, &y, &width, &height);
      glfwGetWindowFrameSize(handle.get(), &left, &top, &right, &bottom);
      int const fit{std::max(1, std::min((width - left - right) / 640, (height - top - bottom) / 480))};
      glfwSetWindowSize(handle.get(), 640 * fit, 480 * fit);
      glfwSetWindowPos(handle.get(), x + left + (width - left - right - 640 * fit) / 2,
                       y + top + (height - top - bottom - 480 * fit) / 2);
    }
  }
  glfwShowWindow(handle.get());
  if(compositor) {
    int width{0};
    int height{0};
    glfwGetWindowSize(handle.get(), &width, &height);
    glfwRestoreWindow(handle.get());
    double const deadline{glfwGetTime() + 1};
    while(glfwGetWindowAttrib(handle.get(), GLFW_MAXIMIZED) && glfwGetTime() < deadline) glfwWaitEventsTimeout(.01);
    int const fit{std::max(1, std::min(width / 640, height / 480))};
    glfwSetWindowSize(handle.get(), 640 * fit, 480 * fit);
  }
  glfwMakeContextCurrent(handle.get());
  glfwSwapInterval(1);
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glDisable(GL_DITHER);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glEnable(GL_TEXTURE_2D);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
  glfwSetWindowUserPointer(handle.get(), this);
  glfwSetWindowCloseCallback(handle.get(), [](GLFWwindow *w){
    self(w).post_event({.type = event_type::close});
  });
  glfwSetWindowFocusCallback(handle.get(), [](GLFWwindow *w, int focus){
    auto &owner{self(w)};
    owner.active = focus != 0;
    if(!owner.active) {
      owner.keys.fill(0);
      owner.capture_mouse(false);
      owner.clicks.fill({});
    }
    owner.post_event({
      .type = event_type::focus,
      .focused = focus != 0
    });
  });
  glfwSetKeyCallback(handle.get(), [](GLFWwindow *w, int key, int, int action, int modifiers){
    self(w).post_event({
      .type = action == GLFW_RELEASE ? event_type::key_up : event_type::key_down,
                       .key = key,
      .modifiers = modifiers,
      .repeat = action == GLFW_REPEAT
    });
  });
  glfwSetCharCallback(handle.get(), [](GLFWwindow *w, unsigned int character){
    self(w).post_event({
      .type = event_type::text,
      .text = utf8(character)
    });
  });
  glfwSetCursorPosCallback(handle.get(), [](GLFWwindow *w, double x, double y){
    self(w).cursor_moved(x, y);
  });
  glfwSetMouseButtonCallback(handle.get(), [](GLFWwindow *w, int button, int action, int modifiers){
    self(w).mouse_button(button, action, modifiers);
  });
  active = glfwGetWindowAttrib(handle.get(), GLFW_FOCUSED) != 0;
}
window::~window() {
  if(handle) {
    glfwMakeContextCurrent(handle.get());
    glDeleteTextures(1, &texture);
  }
}
void window::present(framebuffer const &frame, palette const &colours) {
  if(!handle) {
    pixel_width = frame.width();
    pixel_height = frame.height();
    return;
  }
  auto const pixels{frame.pixels()};
  display.resize(pixels.size());
  for(size_t i{0}; i < pixels.size(); ++i) display[i] = colours.colours[pixels[i]];
  present_rgba(display, frame.width(), frame.height());
}
void window::draw_rgba(std::span<uint32_t const> pixels, int width, int height) {
  if(width <= 0 || height <= 0 || pixels.size() != static_cast<size_t>(width) * height) {
    throw std::runtime_error{"invalid display canvas"};
  }
  pixel_width = width;
  pixel_height = height;
  if(!handle) return;
  glfwMakeContextCurrent(handle.get());
  int buffer_width{0};
  int buffer_height{0};
  glfwGetFramebufferSize(handle.get(), &buffer_width, &buffer_height);
  if(buffer_width <= 0 || buffer_height <= 0) return;
  if(buffer_width != drawable_width || buffer_height != drawable_height) {
    // Mesa's X11 software drawable needs a rendered buffer exchange to apply
    // a resize. Initialise it before using the new viewport; a swap without
    // drawing leaves the first frame clipped to the previous buffer extent.
    if(glfwGetPlatform() == GLFW_PLATFORM_X11) {
      glClearColor(0, 0, 0, 1);
      glClear(GL_COLOR_BUFFER_BIT);
      glfwSwapBuffers(handle.get());
    }
    drawable_width = buffer_width;
    drawable_height = buffer_height;
  }
  glBindTexture(GL_TEXTURE_2D, texture);
  if(texture_width != width || texture_height != height) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    if(glGetError() != GL_NO_ERROR) throw std::runtime_error{"cannot allocate the display texture"};
    texture_width = width;
    texture_height = height;
  }
  texture_pixels.resize(pixels.size());
  for(size_t i{0}; i < pixels.size(); ++i) {
    auto const colour{pixels[i]};
    texture_pixels[i] = {static_cast<uint8_t>(colour >> 16), static_cast<uint8_t>(colour >> 8), static_cast<uint8_t>(colour), 255};
  }
  glViewport(0, 0, buffer_width, buffer_height);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  auto const area{viewport::fit(buffer_width, buffer_height, width, height)};
  glViewport(area.x, buffer_height - area.y - area.height, area.width, area.height);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, texture_pixels.data());
  glBegin(GL_TRIANGLE_STRIP);
  glTexCoord2f(0, 0);
  glVertex2f(-1, 1);
  glTexCoord2f(0, 1);
  glVertex2f(-1, -1);
  glTexCoord2f(1, 0);
  glVertex2f(1, 1);
  glTexCoord2f(1, 1);
  glVertex2f(1, -1);
  glEnd();
}
void window::present_rgba(std::span<uint32_t const> pixels, int width, int height) {
  draw_rgba(pixels, width, height);
  if(handle) glfwSwapBuffers(handle.get());
}
auto window::poll(window_event &event)->bool {
  if(events.empty() && handle) glfwPollEvents();
  if(events.empty()) return false;
  event = std::move(events.front());
  events.pop_front();
  return true;
}
void window::post_event(window_event event) {
  if(event.key >= 0 && event.key <= GLFW_KEY_LAST && (event.type == event_type::key_down || event.type == event_type::key_up)) {
    keys[event.key] = event.type == event_type::key_down;
  }
  if(event.type == event_type::focus && !event.focused) keys.fill(0);
  events.push_back(std::move(event));
}
auto window::keyboard() const->std::span<uint8_t const, GLFW_KEY_LAST + 1> {
  return keys;
}
auto window::pointer_position() const->std::array<int, 2> {
  if(!handle || captured || pointer_override) return pointer;
  double x{0.0};
  double y{0.0};
  glfwGetCursorPos(handle.get(), &x, &y);
  return logical_position(x, y);
}
auto window::logical_position(double x, double y) const->std::array<int, 2> {
  int width{0};
  int height{0};
  int bw{0};
  int bh{0};
  glfwGetWindowSize(handle.get(), &width, &height);
  glfwGetFramebufferSize(handle.get(), &bw, &bh);
  return viewport::fit(bw, bh, pixel_width, pixel_height).logical(x, y, width, height, bw, bh);
}
void window::cursor_moved(double x, double y) {
  auto const position{logical_position(x, y)};
  double dx{0.0};
  double dy{0.0};
  if(motion_valid) {
    dx = x - previous_motion[0];
    dy = y - previous_motion[1];
  }
  int width{0};
  int height{0};
  int bw{0};
  int bh{0};
  glfwGetWindowSize(handle.get(), &width, &height);
  glfwGetFramebufferSize(handle.get(), &bw, &bh);
  auto const delta{viewport::fit(bw, bh, pixel_width, pixel_height).relative(dx, dy, width, height, bw, bh)};
  dx = delta[0] + motion_remainder[0];
  dy = delta[1] + motion_remainder[1];
  int const ix{static_cast<int>(std::trunc(dx))};
  int const iy{static_cast<int>(std::trunc(dy))};
  motion_remainder = {dx - ix, dy - iy};
  previous_motion = {x, y};
  motion_valid = true;
  pointer_override = false;
  if(!captured) pointer = position;
  post_event({
    .type = event_type::motion,
    .x = position[0],
    .y = position[1],
              .dx = ix,
    .dy = iy
  });
}
void window::mouse_button(int button, int action, int modifiers) {
  if(button < 0 || button > GLFW_MOUSE_BUTTON_LAST) return;
  // A click belongs to the physical pointer, including after a compositor
  // declined a keyboard-focus warp or coalesced its motion notification.
  pointer_override = false;
  auto const position{pointer_position()};
  auto &click{clicks[button]};
  if(action == GLFW_PRESS) {
    auto const now{ticks()};
    bool const nearby{std::abs(position[0] - click.position[0]) <= 4 && std::abs(position[1] - click.position[1]) <= 4};
    click.count = click.count && now - click.time <= 500 && nearby ? click.count + 1 : 1;
    click.time = now;
    click.position = position;
  }
  post_event({
    .type = action == GLFW_RELEASE ? event_type::button_up : event_type::button_down,
              .modifiers = modifiers,
    .button = button,
    .x = position[0],
    .y = position[1],
    .clicks = click.count
  });
}
void window::title(std::string_view value) {
  if(handle) glfwSetWindowTitle(handle.get(), std::string{value}.c_str());
}
void window::capture_mouse(bool value) {
  if(captured == value) return;
  captured = value;
  motion_valid = false;
  motion_remainder = {};
  if(handle) {
    glfwSetInputMode(handle.get(), GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if(glfwRawMouseMotionSupported()) glfwSetInputMode(handle.get(), GLFW_RAW_MOUSE_MOTION, captured ? GLFW_TRUE : GLFW_FALSE);
    glfwGetCursorPos(handle.get(), &previous_motion[0], &previous_motion[1]);
    motion_valid = true;
  }
}
void window::move_pointer(int x, int y) {
  pointer = {x, y};
  pointer_override = true;
  if(!handle || captured) return;
  int width{0};
  int height{0};
  int bw{0};
  int bh{0};
  glfwGetWindowSize(handle.get(), &width, &height);
  glfwGetFramebufferSize(handle.get(), &bw, &bh);
  auto const position{viewport::fit(bw, bh, pixel_width, pixel_height).cursor(x, y, width, height, bw, bh)};
  if(glfwGetPlatform() != GLFW_PLATFORM_WAYLAND && active) {
    glfwSetCursorPos(handle.get(), position[0], position[1]);
    // X11 can coalesce the warp notification with the next physical move.
    // Once warped, query the real pointer instead of retaining its old target.
    pointer_override = false;
  }
}
auto window::native_handle() const->GLFWwindow * {
  return handle.get();
}
} // namespace earthsiege2
