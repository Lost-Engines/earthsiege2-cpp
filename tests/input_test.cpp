#include <cstdlib>
#include <iostream>
#include "resources/replay.h"
#include "simulation/device_input.h"
using earthsiege2::binary_reader;
using earthsiege2::binary_writer;
using earthsiege2::read_file;
using earthsiege2::read_replay;
using earthsiege2::read_replay_frame;
using earthsiege2::replay_player;
using earthsiege2::tape_input;
using earthsiege2::write_replay;
using earthsiege2::write_replay_frame;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected tapes and native input fixture"};
    }
    size_t frames{0};
    for(auto name : {"DEMO1.TAP", "DEMO2.TAP", "DEMO3.TAP"}) {
      auto raw = read_file(std::filesystem::path{argv[1]} / name);
      auto tape = read_replay(raw);
      if(write_replay(tape) != raw) {
        throw std::runtime_error{std::string{name} + ": tape round-trip"};
      }
      replay_player player{tape};
      for(auto const &f : tape.frames) {
        if(player.next() != &f) {
          throw std::runtime_error{"replay record progression"};
        }
      }
      if(player.next() || player.running()) {
        throw std::runtime_error{"replay EOF"};
      }
      replay_player abort{tape};
      if(abort.next(0x412, true) || !abort.abort_requested() || abort.running()) {
        throw std::runtime_error{"live replay abort"};
      }
      replay_player recorded{tape};
      if(!recorded.next(0x10, true) || !recorded.abort_requested()) {
        throw std::runtime_error{"demo live-key abort"};
      }
      frames += tape.frames.size();
      raw.pop_back();
      bool rejected{false};
      try {
        read_replay(raw);
      } catch(std::runtime_error const &) {
        rejected = true;
      }
      if(!rejected) {
        throw std::runtime_error{"truncated tape accepted"};
      }
    }
    auto raw = read_file(argv[2]);
    binary_reader file{raw, "original input blocks"};
    auto magic = file.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2INP01") {
      file.fail("fixture magic");
    }
    auto count = file.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      auto length = file.integer<uint32_t>();
      bool backturn = file.integer<uint8_t>();
      bool latch = file.integer<uint8_t>();
      auto encoded = file.take(length);
      binary_reader input{encoded, "record"};
      auto frame = read_replay_frame(input);
      input.require_end();
      binary_writer writer;
      write_replay_frame(writer, frame);
      auto roundtrip = writer.take();
      if(!std::equal(roundtrip.begin(), roundtrip.end(), encoded.begin(), encoded.end())) {
        file.fail("record round-trip");
      }
      auto expected = file.take(48);
      auto actual = tape_input(frame, backturn, {latch, latch}).snapshot();
      if(!std::equal(actual.begin(), actual.end(), expected.begin(), expected.end())) {
        file.fail("native input block " + std::to_string(i));
      }
    }
    file.require_end();
    std::cout << frames << " complete tape records round-trip; " << count
              << " original device blocks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
