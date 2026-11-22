#include "animation_thread.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"
#include "simulation/model_instance.h"
#include "simulation/model_math.h"

namespace earthsiege2 {

animation_thread::animation_thread(animation_list const &animation) : source{animation} {
  set(0);
}

auto animation_thread::sequence(int index) const->animation_sequence const & {
  return source.sequences.at(static_cast<size_t>(index < 0 ? current.sequence : index));
}

auto animation_thread::next(int frame, int index) const->int16_t {
  auto const &s{sequence(index)};
  auto const count{static_cast<int>(s.frames.size())};
  return static_cast<int16_t>(s.cyclic ? (frame + 1) % count : std::min(frame + 1, count - 1));
}

auto animation_thread::previous(int frame, int index) const->int16_t {
  auto const &s{sequence(index)};
  auto const count{static_cast<int>(s.frames.size())};
  return static_cast<int16_t>(s.cyclic ? (frame + count - 1) % count : std::max(0, frame - 1));
}

void animation_thread::load_ground(int index) {
  current.movement = source.poses.at(static_cast<size_t>(index));
  current.ground = true;
}

void animation_thread::frame_ground() {
  auto const &s{sequence()};
  if(s.ground_movement) {
    load_ground(s.pose_indices.at(static_cast<size_t>(current.frame) * s.parts.size()));
  } else {
    current.ground = false;
  }
}

auto animation_thread::ground_transform(int numerator, int denominator) const->model_transform {
  if(!denominator) throw std::domain_error{"zero animation duration"};
  vec3<int16_t> rotation;
  for(size_t i{0}; i < 3; ++i) rotation[i] = wrap_word(static_cast<int>(wrap_word(current.movement.rotation[i])) * numerator / denominator);
  auto result{rotation_transform(rotation)};
  for(size_t i{0}; i < 3; ++i) result.translation[i] = static_cast<int>(current.movement.translation[i]) * numerator / denominator;
  return result;
}

auto animation_thread::world() const->model_transform {
  return current.ground ? compose_transforms(ground_transform(current.offset, current.duration), current.root) : current.root;
}

void animation_thread::seed(model_transform const &position) {
  current.root = current.ground ? compose_transforms(inverse_transform(ground_transform(current.offset, current.duration)), position) : position;
}

void animation_thread::commit(bool backward) {
  if(!current.ground) return;
  auto const movement{ground_transform()};
  current.root = compose_transforms(backward ? inverse_transform(movement) : movement, current.root);
}

void animation_thread::set(int16_t index, int16_t frame, int16_t offset) {
  auto const &s{sequence(index)};
  current.sequence = current.next_sequence = index;
  current.frame = frame;
  current.next_frame = next(frame);
  current.offset = offset;
  current.duration = wrap_word(s.frames.at(static_cast<size_t>(frame)).duration);
  frame_ground();
  current.request = current.request_frame = current.armed_frame = -1;
  current.request_flags = 0;
  current.flags = 1;
}

void animation_thread::seek(int16_t index, int16_t position) {
  auto const &s{sequence(index)};
  int total{0};
  for(auto const &f : s.frames) total += f.duration;
  int offset{(position * (total - 1)) >> 14};
  size_t frame{0};
  while(offset >= s.frames.at(frame).duration) offset -= s.frames[frame++].duration;
  set(index, wrap_word(frame), wrap_word(offset));
}

void animation_thread::find_transition() {
  bool const backward{current.rate < 0};
  int frame{backward ? current.frame : current.next_frame};
  int const start{frame};
  auto const &s{sequence()};
  for(;;) {
    auto const &f{s.frames.at(static_cast<size_t>(frame))};
    for(size_t i{f.first_transition}; i < f.first_transition + f.transition_count; ++i) {
      auto const &t{source.transitions.at(i)};
      if(t.destination_sequence != current.request) continue;
      current.transition_duration = wrap_word(t.tick);
      current.destination = wrap_word(t.destination_sequence);
      current.destination_frame = wrap_word(t.destination_frame);
      current.transition_key = wrap_word(t.ground_movement);
      current.armed_frame = wrap_word(frame);
      auto const &destination{sequence(current.destination)};
      if(current.request_frame == -1 || destination.cyclic || (backward ? current.destination_frame > current.request_frame : current.destination_frame < current.request_frame) || (current.destination_frame == current.request_frame && !current.offset)) return;
    }
    int const following{backward ? previous(frame) : next(frame)};
    if(following == frame || following == start) break;
    frame = following;
  }
  current.armed_frame = -1;
}

void animation_thread::target(int16_t index, int16_t frame, int16_t flags) {
  if(index < -1 || index >= static_cast<int>(source.sequences.size())) throw std::out_of_range{"animation target sequence"};
  current.request = index;
  current.request_frame = frame;
  current.request_flags = flags;
  current.flags &= ~1;
  if(index != -1 && !(current.sequence == index && current.frame == frame && !current.offset)) {
    find_transition();
  } else {
    current.flags |= 1;
    current.armed_frame = -1;
  }
}

void animation_thread::restore(animation_thread const &saved) {
  if(&source != &saved.source) throw std::invalid_argument{"cannot restore a different animation source"};
  current = saved.current;
}

void animation_thread::clear_target() {
  current.armed_frame = current.request_frame = current.request = -1;
  current.request_flags = 0;
  current.flags = 1;
}

void animation_thread::set_rate(int16_t rate) {
  bool const changed{(current.rate < 0) != (rate < 0)};
  current.rate = rate;
  if(changed) target(current.request, current.request_frame, current.request_flags);
}

auto animation_thread::arrival()->bool {
  if(current.sequence == current.request && (current.request_frame == -1 || current.frame == current.request_frame)) {
    current.flags |= 1;
    return current.request_flags & 1;
  }
  return false;
}

void animation_thread::step(int16_t delta) {
  if((current.flags & 1) && (current.request_flags & 1)) return;
  delta = wrap_word(static_cast<int>(delta) * current.rate >> 8);
  if(!delta) return;
  auto offset{wrap_word(current.offset + delta)};
  if(offset < 0 && !current.frame && current.armed_frame != 0 && previous(0) == 0) offset = 0;
  if(!offset) {
    current.offset = 0;
    if(current.flags & 2) {
      current.next_sequence = current.sequence;
      current.next_frame = next(current.frame);
      current.duration = wrap_word(sequence().frames.at(static_cast<size_t>(current.frame)).duration);
      current.flags &= ~2;
      frame_ground();
    }
    arrival();
    return;
  }
  unsigned int guard{0};
  if(offset >= current.duration) {
    while(offset && offset >= current.duration) {
      if(++guard > 65536) throw std::runtime_error{"non-advancing forward animation"};
      commit();
      current.sequence = current.next_sequence;
      current.frame = current.next_frame;
      offset = wrap_word(offset - current.duration);
      if(current.frame == current.armed_frame) {
        current.next_sequence = current.destination;
        current.next_frame = current.destination_frame;
        current.duration = current.transition_duration;
        current.armed_frame = -1;
        current.flags |= 2;
        load_ground(current.transition_key);
      } else {
        current.next_frame = next(current.next_frame, current.next_sequence);
        current.duration = wrap_word(sequence().frames.at(static_cast<size_t>(current.frame)).duration);
        if(!current.duration) offset = 0;
        current.flags &= ~2;
        frame_ground();
      }
      current.offset = 0;
      if(arrival()) offset = 0;
    }
    current.offset = offset;
    return;
  }
  if(offset < 0) {
    while(offset < 0) {
      if(++guard > 65536) throw std::runtime_error{"non-advancing reverse animation"};
      current.next_sequence = current.sequence;
      current.next_frame = current.frame;
      if(current.frame == current.armed_frame) {
        current.sequence = current.destination;
        current.frame = current.destination_frame;
        current.duration = current.transition_duration;
        current.armed_frame = -1;
        current.flags |= 2;
        load_ground(current.transition_key);
      } else {
        current.frame = previous(current.frame);
        current.duration = wrap_word(sequence().frames.at(static_cast<size_t>(current.frame)).duration);
        current.flags &= ~2;
        frame_ground();
      }
      commit(true);
      if(-offset > current.duration) {
        current.offset = 0;
        offset = wrap_word(offset + current.duration);
      } else {
        current.offset = wrap_word(offset + current.duration);
        offset = 0;
      }
      if(arrival()) current.offset = offset = 0;
    }
    return;
  }
  current.offset = offset;
}

auto animation_thread::state() const->animation_state const & {
  return current;
}

auto animation_thread::elapsed() const->int {
  int result{current.offset};
  for(int i{0}; i < current.frame; ++i) result += sequence().frames.at(i).duration;
  return result;
}

auto animation_thread::fraction() const->int16_t {
  return current.duration ? wrap_word((current.offset * 1024 + current.duration / 2) / current.duration) : 0;
}

void animation_thread::apply(model_instance &instance) const {
  instance.apply_frame(current.sequence, current.frame, current.next_sequence, current.next_frame, fraction());
  instance.update();
}

} // namespace earthsiege2
