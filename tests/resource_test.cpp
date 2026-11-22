#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "model_fingerprint.h"
#include "resources/artwork.h"
#include "resources/resource_store.h"
#include "resources/strings.h"

namespace {

void append(std::vector<uint8_t> &out, uint32_t value, unsigned int size) {
  for(unsigned int i{0}; i < size; ++i) out.push_back(static_cast<uint8_t>(value >> (i * 8)));
}

void append(std::vector<uint8_t> &out, earthsiege2::bytes data) {
  out.insert(out.end(), data.begin(), data.end());
}

} // anonymous namespace

int main(int argc, char **argv) {
  try {
    if(argc != 3) throw std::runtime_error{"expected data and fixture paths"};
    earthsiege2::resource_store store{argv[1]};
    std::ifstream fixtures{argv[2]};
    if(!fixtures) throw std::runtime_error{"cannot read fixtures"};
    std::string program;
    std::string key;
    std::string archive;
    std::string kind;
    uint32_t size{0};
    uint32_t raw_crc{0};
    uint32_t count{0};
    uint32_t decoded_crc{0};
    size_t checked{0};
    size_t images{0};
    size_t glyphs{0};
    size_t models{0};
    size_t roots{0};
    while(fixtures >> program >> key >> archive >> size >> raw_crc >> kind >> count >> decoded_crc) {
      auto const target{program == "shell" ? earthsiege2::program::shell : earthsiege2::program::simulator};
      auto const *reference{store.find(key, target)};
      if(!reference || reference->archive_name != archive) throw std::runtime_error{"resource precedence mismatch: " + key};
      auto const data{store.read(key, target)};
      if(data.size() != size || earthsiege2::crc32(data) != raw_crc) throw std::runtime_error{"raw payload mismatch: " + key};
      std::vector<uint8_t> decoded;
      size_t decoded_count{0};
      if(kind == "model") {
        auto const model{earthsiege2::read_model(data)};
        decoded_count = model.roots.size();
        decoded = fixture::model_fingerprint{}(model);
        ++models;
        roots += decoded_count;
      } else if(kind == "groups") {
        auto const groups{earthsiege2::read_string_groups(data)};
        decoded_count = groups.size();
        append(decoded, decoded_count, 4);
        for(auto const &group : groups) {
          append(decoded, group.size(), 4);
          for(auto const &s : group) {
            decoded.insert(decoded.end(), s.text.begin(), s.text.end());
            decoded.push_back(0);
            append(decoded, s.attributes.size(), 4);
            append(decoded, s.attributes);
          }
        }
      } else if(kind == "image") {
        auto const frames{earthsiege2::read_bitmaps(data)};
        decoded_count = frames.size();
        for(auto const &image : frames) {
          append(decoded, image.width, 4);
          append(decoded, image.height, 4);
          append(decoded, image.flags, 1);
          append(decoded, image.pixels);
        }
        images += frames.size();
      } else if(kind == "palette") {
        auto const palette{earthsiege2::read_palette(data)};
        for(auto const &colour : palette.dac_colours) append(decoded, colour);
        decoded_count = palette.shade_ramps.size();
        append(decoded, decoded_count, 4);
        for(auto const &ramp : palette.shade_ramps) {
          append(decoded, ramp.size(), 4);
          for(auto value : ramp) append(decoded, value, 2);
        }
      } else if(kind == "font") {
        auto const font{earthsiege2::read_font(data)};
        append(decoded, font.height, 4);
        append(decoded, font.baseline, 4);
        append(decoded, font.ink_height, 4);
        for(unsigned int code{0}; code < font.glyphs.size(); ++code) {
          if(!font.glyphs[code]) continue;
          auto const &glyph{*font.glyphs[code]};
          ++decoded_count;
          append(decoded, code, 2);
          append(decoded, glyph.width, 2);
          append(decoded, glyph.pixels);
        }
        glyphs += decoded_count;
      } else if(kind == "strings") {
        auto const strings{earthsiege2::read_indexed_strings(data)};
        decoded_count = strings.size();
        for(auto const &text : strings) {
          decoded.insert(decoded.end(), text.begin(), text.end());
          decoded.push_back(0);
        }
      }
      if(decoded_count != count || earthsiege2::crc32(decoded) != decoded_crc) throw std::runtime_error{"decoded payload mismatch: " + key};
      ++checked;
    }
    if(!fixtures.eof() || checked != store.entries(earthsiege2::program::shell).size() + store.entries(earthsiege2::program::simulator).size()) {
      throw std::runtime_error{"fixture catalogue is incomplete"};
    }
    unsigned int rejected{0};
    for(size_t length{0}; length < 34; ++length) {
      auto const data{store.read("dfn/font.dfn", earthsiege2::program::shell)};
      try {
        earthsiege2::read_font(data.first(length));
      } catch(std::runtime_error const &) {
        ++rejected;
      }
    }
    if(rejected != 34) throw std::runtime_error{"truncated font was accepted"};
    std::cout << checked << " resources, " << images << " frames, " << glyphs << " glyphs, " << models << " models with " << roots << " roots; all decoded bytes match analysis\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
