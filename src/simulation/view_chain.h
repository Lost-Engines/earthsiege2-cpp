#pragma once
#include <span>
#include <vector>
#include "view_camera.h"
namespace earthsiege2 {
struct camera_subject {
  int id{0};
  int group{0};
  int height{0};
  vec3<int16_t> eye{};
  vec3<int16_t> centre{};
};
struct retained_camera {
  int subject{-1};
  view_camera camera;
};
// The squad-size pool retains the first objects visited, plus one reused spare.
// Queued cockpit transitions are applied by the view manager on a later pass.
class view_chain {
  int player_{0};
  std::vector<retained_camera> cameras_;
  size_t active_{0};
  auto find(int id, std::span<camera_subject const> subjects) const->camera_subject const &;

public:
  int mode{2};
  int pending{2};
  int chosen{0};
  int viewed{0};
  bool control{false};
  bool preferred{true};
  bool follow_chosen{false};
  int caption_frames{0};
  int caption_subject{-1};
  bool caption_control{false};
  view_chain(int player, size_t retained_count, camera_subject const &subject);
  auto current()->view_camera & {
    return cameras_.at(active_).camera;
  }
  auto current() const->view_camera const & {
    return cameras_.at(active_).camera;
  }
  auto retained() const->std::span<retained_camera const> {
    return cameras_;
  }
  auto active() const->size_t {
    return active_;
  }
  void select(int id, std::span<camera_subject const> subjects);
  // -1 means no queued cockpit-view command, 2 enters outside and 3 leaves it.
  auto command(int key, bool developer, std::span<camera_subject const> subjects)->int;
  auto chase(unsigned frames)->int;
  void apply(bool transition, std::span<camera_subject const> subjects);
};
} // namespace earthsiege2
