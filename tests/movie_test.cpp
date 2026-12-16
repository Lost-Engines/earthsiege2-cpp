#include <cstdlib>
#include <fstream>
#include <iostream>
#include "media/movie.h"
#include "resources/binary_reader.h"
#include "resources/binary_writer.h"
using earthsiege2::binary_writer;
using earthsiege2::crc32;
using earthsiege2::movie_decoder;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected AVI directory and comparison manifest"};
    }
    std::ifstream manifest{argv[2]};
    std::string name;
    int width;
    int height;
    int frames;
    uint32_t video_crc;
    uint32_t audio_crc, scalar_crc;
    // SIMD and portable FFmpeg round resampled audio differently. Require
    // one complete reference set across the entire collection.
    bool simd = true, scalar = true;
    size_t audio_bytes;
    size_t tested{0};
    size_t total_frames{0};
    while(manifest >> name >> width >> height >> frames >> video_crc >> audio_bytes >> audio_crc >> scalar_crc) {
      movie_decoder movie{std::filesystem::path{argv[1]} / name};
      binary_writer checksums;
      binary_writer pcm;
      int count{0};
      double last{-1};
      auto append_sound{[&]{
        for(auto sample : movie.take_audio()) {
          pcm.integer(sample);
        }
      }};
      while(movie.next()) {
        if(movie.width() != width || movie.height() != height || movie.time() < last) {
          throw std::runtime_error{name + ": frame dimensions or clock"};
        }
        last = movie.time();
        std::vector<uint8_t> rgb;
        rgb.reserve(movie.pixels().size() * 3);
        for(auto pixel : movie.pixels()) {
          rgb.push_back(uint8_t(pixel >> 16));
          rgb.push_back(uint8_t(pixel >> 8));
          rgb.push_back(uint8_t(pixel));
        }
        checksums.integer(crc32(rgb));
        ++count;
        append_sound();
      }
      append_sound();
      auto video = checksums.take();
      auto sound = pcm.take();
      auto const actual = crc32(sound);
      simd &= actual == audio_crc;
      scalar &= actual == scalar_crc;
      if(count != frames || crc32(video) != video_crc || sound.size() != audio_bytes ||
         (!simd && !scalar)) {
        std::cerr << name << ": frames " << count << '/' << frames << ", RGB " << crc32(video) << '/'
                  << video_crc << ", PCM bytes " << sound.size() << '/' << audio_bytes << ", PCM "
                  << actual << '/' << audio_crc << '/' << scalar_crc << '\n';
        return EXIT_FAILURE;
      }
      ++tested;
      total_frames += count;
    }
    if(!manifest.eof() || tested != 93) {
      throw std::runtime_error{"incomplete movie fixture"};
    }
    std::cout << tested << " original AVIs, " << total_frames
              << " RGB frames and complete stereo PCM match FFmpeg captures\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
