#pragma once
#include "resources/model.h"

namespace earthsiege2 {
class model_instance;

struct animation_state {
  int16_t sequence{0};
  int16_t frame{0};
  int16_t next_sequence{0};
  int16_t next_frame{0};
  int16_t armed_frame{0};
  int16_t destination{0};
  int16_t destination_frame{0};
  int16_t transition_duration{0};
  int16_t transition_key{0};
  int16_t request{0};
  int16_t request_frame{0};
  int16_t request_flags{0};
  int16_t offset{0};
  int16_t duration{0};
  bool ground{false};
  animation_pose movement{};
  int16_t rate{256};
  int16_t flags{0};
  model_transform root;
};

class animation_thread {
private:
  animation_list const &source;
  animation_state current;
  auto sequence(int index = -1) const->animation_sequence const &;
  auto next(int frame, int sequence = -1) const->int16_t;
  auto previous(int frame, int sequence = -1) const->int16_t;
  void load_ground(int index);
  void frame_ground();
  auto ground_transform(int numerator = 1, int denominator = 1) const->model_transform;
  void commit(bool backward = false);
  void find_transition();
  auto arrival()->bool;

public:
  explicit animation_thread(animation_list const &animation);
  void set(int16_t sequence, int16_t frame = 0, int16_t offset = 0);
  void seek(int16_t sequence, int16_t position);
  void target(int16_t sequence, int16_t frame = -1, int16_t flags = 0);
  void set_rate(int16_t rate);
  void clear_target();
  void restore(animation_thread const &saved);
  void seed(model_transform const &world);
  void step(int16_t delta);
  void apply(model_instance &instance) const;
  auto world() const->model_transform;
  auto state() const->animation_state const &;
  auto elapsed() const->int;
  auto fraction() const->int16_t;
};

} // namespace earthsiege2
