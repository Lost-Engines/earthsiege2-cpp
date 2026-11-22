#include <array>
#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "shell/chrome.h"
using earthsiege2::binary_reader;
using earthsiege2::crc32;
using earthsiege2::framebuffer;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_font;
using earthsiege2::read_palette;
using earthsiege2::rectangle;
using earthsiege2::resource_store;
using earthsiege2::shell_painter;
using earthsiege2::text_alignment;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected data and fixture"};
    }
    resource_store resources{argv[1]};
    auto const face = read_font(resources.read("dfn/font2.dfn", program::shell));
    auto const data = read_file(argv[2]);
    binary_reader file{data, "shell paints"};
    auto tag = file.take(8);
    if(std::string_view{reinterpret_cast<char const *>(tag.data()), 8} != "ES2UI001") {
      throw std::runtime_error{"invalid fixture"};
    }
    auto count = file.integer<uint32_t>();
    for(unsigned int index = 0; index < count; ++index) {
      std::array<int, 18> p{};
      for(auto &v : p) {
        v = file.integer<int32_t>();
      }
      auto text = file.take(file.integer<uint32_t>());
      std::string_view caption{reinterpret_cast<char const *>(text.data()), text.size()};
      auto expected = file.integer<uint32_t>();
      framebuffer frame{240, 100};
      for(int y = 0; y < 100; ++y) {
        for(int x = 0; x < 240; ++x) {
          frame.pixel(x, y, ((x / 8 + y / 4) % 17) + 20);
      }
        }
      shell_painter ui{frame, face};
      rectangle r{p[1], p[2], p[3], p[4]};
      auto backing = p[15] < 0 ? std::optional<uint8_t>{} : std::optional<uint8_t>{uint8_t(p[15])};
      switch(p[0]) {
      case 0:
        ui.panel(r, p[5], p[12]);
        break;
      case 1:
        ui.framed(r, p[5], p[7], p[12]);
        break;
      case 2:
        ui.titled(r, p[5], p[7], p[8], p[9], p[10], p[11], p[12], p[13]);
        break;
      case 3:
        ui.button(r, p[5], caption, p[6], p[14], backing);
        break;
      case 4:
        ui.text(r, caption, text_alignment(p[16]), p[6], backing);
        break;
      case 6:
        ui.divider(r, p[5], p[7], p[9], p[12]);
        break;
      case 5:
        ui.edit(r, caption, p[6], p[17]);
        break;
      }
      auto actual = crc32(frame.pixels());
      if(actual != expected) {
        frame.save("shell-paint-actual.ppm", read_palette(resources.read("dpl/palette.dpl", program::shell)));
        throw std::runtime_error{"widget " + std::to_string(index) + ": expected " +
                                 std::to_string(expected) + ", actual " + std::to_string(actual)};
      }
    }
    file.require_end();
    std::cout << count << " original shell widget paints match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
