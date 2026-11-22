#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "simulation/joystick_input.h"
#include "simulation/locomotion.h"
using earthsiege2::binary_reader;
using earthsiege2::centre_body_axes;
using earthsiege2::game_options;
using earthsiege2::input_context;
using earthsiege2::joystick_capabilities;
using earthsiege2::joystick_input;
using earthsiege2::joystick_response;
using earthsiege2::joystick_sample;
using earthsiege2::read_file;
using earthsiege2::read_keyjoy;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"native fixture required"};
  }
  auto bytes = read_file(argv[1]);
  binary_reader f{bytes};
  if(std::string_view{reinterpret_cast<char const *>(f.take(8).data()), 8} != "ES2JOY02") {
    throw std::runtime_error{"fixture signature"};
  }
  auto next{[&]{return f.integer<int32_t>();}};
  int values = next();
  int histories = next();
  int steps = next();
  int centres = next();
  for(int start{0}; start < values; start += 4) {
    for(int j{0}; j < 4; ++j) {
      if(joystick_response(uint16_t(start + j)) != next()) {
        throw std::runtime_error{"axis response mismatch at " + std::to_string(start + j)};
      }
    }
    for(int j{0}; j < 8; ++j) {
      if(next() != ((start / 4 >> j) & 1)) {
        throw std::runtime_error{"native button response"};
      }
    }
    for(int j{0}; j < 4; ++j) {
      if(next() != ((start / 1024 >> j) & 1)) {
        throw std::runtime_error{"native hat response"};
      }
    }
  }
  for(int history{0}; history < histories; ++history) {
    joystick_input input;
    game_options options;
    for(auto &v : options) {
      v = uint8_t(next());
    }
    joystick_capabilities cap;
    cap.present = next();
    cap.buttons = next();
    cap.throttle = next();
    cap.rudder = next();
    cap.hat = next();
    next();
    input_context context;
    context.razor = next();
    context.reverse = {bool(next()), bool(next()), bool(next()), bool(next())};
    for(int step{0}; step < steps; ++step) {
      int mask = next();
      std::array<bool, 14> keys;
      for(int i{0}; i < 14; ++i) {
        keys[i] = (mask >> i) & 1;
      }
      joystick_sample stick;
      for(auto &v : stick.axes) {
        v = next();
      }
      int buttons = next();
      int hat = next();
      for(int i{0}; i < 8; ++i) {
        stick.buttons[i] = (buttons >> i) & 1;
      }
      for(int i{0}; i < 4; ++i) {
        stick.hat[i] = (hat >> i) & 1;
      }
      context.camera = next();
      context.missile = next();
      int latch = next();
      int state = next();
      if(latch >= 0) {
        input.latch(latch, state);
      }
      int dispatch = next();
      auto result = input.build(keys, uint8_t(mask >> 14), stick, cap, options, context);
      std::vector<int> actual(result.axes.begin(), result.axes.end());
      actual.push_back(result.trigger);
      for(auto v : result.buttons) {
        actual.push_back(v);
      }
      for(auto v : result.hat) {
        actual.push_back(v);
      }
      for(auto v : input.camera_axes) {
        actual.push_back(v);
      }
      for(auto v : input.latches) {
        actual.push_back(v.enabled);
      }
      for(auto v : input.latches) {
        actual.push_back(v.held);
      }
      actual.push_back(input.keyboard_hold);
      for(size_t i{0}; i < actual.size(); ++i) {
        int expected = next();
        if(actual[i] != expected) {
          throw std::runtime_error{"binding history " + std::to_string(history) + " step " +
                                   std::to_string(step) + " field " + std::to_string(i) + ": " +
                                   std::to_string(actual[i]) + " != " + std::to_string(expected)};
        }
      }
      if(dispatch) {
        int count = next();
        auto action = input.action(result, options, context.razor);
        if(count != int(action.has_value()) || (action && *action != next())) {
          throw std::runtime_error{"native button dispatch mismatch"};
        }
        for(auto v : input.latches) {
          if(int(v.enabled) != next()) {
            throw std::runtime_error{"dispatch latch"};
          }
        }
        for(auto v : input.latches) {
          if(int(v.held) != next()) {
            throw std::runtime_error{"dispatch held state"};
          }
        }
      }
    }
  }
  for(int i{0}; i < centres; ++i) {
    int16_t heading = next();
    int16_t twist = next();
    int16_t target = next();
    int16_t speed = next();
    auto c = centre_body_axes(heading, twist, target, speed);
    if(c.steering != next() || c.twist != next() || c.finished != bool(next())) {
      throw std::runtime_error{"native body centring mismatch at " + std::to_string(i)};
    }
  }
  if(f.remaining()) {
    throw std::runtime_error{"unread fixture data"};
  }
  auto settings = read_keyjoy("[Keyjoy]\nTilt = Reverse\nBackturn = Default\nMissile=Reverse ; "
                              "comment\nRudder=Reverse\n[Other]\nTilt=Default\n");
  if(!settings.tilt || settings.backturn || !settings.missile || !settings.rudder) {
    throw std::runtime_error{"keyjoy configuration"};
  }
  std::cout << values << " original axis values and " << histories * steps << " binding/latch steps and "
            << centres << " body-centring cases match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}
