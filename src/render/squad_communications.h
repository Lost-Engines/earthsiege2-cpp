#pragma once
#include "render/cockpit_messages.h"
#include "render/training_text.h"
#include "simulation/speech_timeline.h"
#include "simulation/squad_radio.h"
namespace earthsiege2 {
auto pilot_caption_plan(std::string_view caption, int slot, rectangle rect, font const &face,
                        std::span<uint8_t const, 27> colours, int screen_width = 640)
->std::vector<std::vector<int32_t>>;
struct radio_picture {
  bitmap const *image{nullptr};
  vec2<int32_t> offset{};
  int slot{-1};
  int phase{0};
};
class squad_communications : private radio_hooks {
  struct seat {
    int actor{-1};
    int pilot{-1};
    int bank{0};
    std::string name;
    std::string voice;
    radio_picture picture;
    std::vector<bitmap> portraits;
    std::array<vec2<int32_t>, 28> offsets{};
    std::vector<uint8_t> script;
    speech_timeline speech;
    unsigned static_cursor{0};
    bool scream_static{false};
    bool previous_scream{false};
  };
  resource_store const &resources;
  std::array<seat, 3> seats;
  std::map<int, std::vector<attributed_string>> catalogs;
  std::vector<bitmap> static_images;
  font red;
  font dark;
  font white;
  int training{0};
  training_text instruction;
  std::string headquarters;
  std::array<uint8_t, 27> colours;
  random_state owned_random;
  random_state &random;
  uint32_t now_{0};
  radio_picture picture;
  radio_picture mfd_picture;
  std::string caption;
  int caption_slot{-1};
  void begin(queued_message const &message);
  auto show(queued_message const &message)->bool;
  auto erase()->bool;
  void publish(int slot, bitmap const &image, vec2<int32_t> offset = {});
  void service_speech() override;
  auto start_speech(int slot)->bool override;
  auto speech_frame(int slot)->int override;
  void ready(int token) override;
  void cancel(int token) override;
  auto static_playing()->bool override;
  void hiss() override;
  void idle(int slot) override;
  auto flush(int slot)->bool override;
  void static_frame(int slot) override;
  void portrait(int slot, int frame) override;
  void scream(int slot) override;

public:
  message_port port;
  squad_radio radio;
  int mode{2};
  bool disabled{false};
  bool transition{false};
  bool heads_down{false};
  std::function<void(std::string const &)> speak;
  std::function<void(int)> tone;
  std::function<bool()> hiss_playing;
  squad_communications(resource_store const &resources, mission_scene const &scene,
                       std::span<squad_member const> squad, size_t player, int training_mission = 0,
                       random_state *presentation = nullptr);
  squad_communications(squad_communications const &) = delete;
  auto operator=(squad_communications const &)->squad_communications & = delete;
  auto actor(int slot) const->int {
    return seats.at(slot).actor;
  }
  auto name(int slot) const->std::string const & {
    return seats.at(slot).name;
  }
  auto box_picture(int slot) const->radio_picture {
    return seats.at(slot).picture;
  }
  void post(int id, int actor, uint32_t now);
  void handle(combat_event const &event, uint32_t now);
  void update(uint32_t now, mission_combat const &combat);
  auto transmission() const->radio_picture;
  void draw_transmission(framebuffer &frame, cockpit_layout const &layout) const;
  void draw_caption(framebuffer &frame, cockpit_layout const &layout) const;
};
} // namespace earthsiege2
