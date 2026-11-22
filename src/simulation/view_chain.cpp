#include "view_chain.h"
#include <algorithm>
#include <stdexcept>
namespace earthsiege2 {
view_chain::view_chain(int player, size_t count, camera_subject const &subject)
    : player_{player},
      cameras_(count + 2),
      active_{count},
      chosen{player},
      viewed{player} {
  // Unused native cameras are zero-initialised, including their mode.
  for(auto &c : cameras_) {
    c.camera.mode = 0;
  }
  cameras_[active_].subject = player;
  current().mode = 2;
  current().eye = subject.eye;
  current().centre = subject.centre;
}
auto view_chain::find(int id, std::span<camera_subject const> subjects) const->camera_subject const & {
  auto at = std::ranges::find(subjects, id, &camera_subject::id);
  if(at == subjects.end()) {
    throw std::runtime_error{"camera subject is absent"};
  }
  return *at;
}
void view_chain::select(int id, std::span<camera_subject const> subjects) {
  size_t next = cameras_.size() - 1;
  bool attach{true};
  for(size_t i{0}; i + 2 < cameras_.size(); ++i) {
    if(cameras_[i].subject == id || cameras_[i].subject < 0) {
      next = i;
      attach = cameras_[i].subject != id;
      break;
    }
  }
  if(attach) {
    cameras_[next] = cameras_[active_];
    active_ = next;
    if(!current().locked) {
      auto const &s{find(id, subjects)};
      cameras_[active_].subject = id;
      current().eye = s.eye;
      current().attach(s.centre);
    }
  } else {
    active_ = next;
    if(!current().locked) {
      current().mode = 1;
    }
  }
  viewed = id;
  control = id != player_ || preferred;
}
auto view_chain::command(int key, bool developer, std::span<camera_subject const> subjects)->int {
  if(key == 0x414) {
    if(developer) {
      control = !control;
    }
    return -1;
  }
  if(key == 0x1c || key == 0x0f) {
    if(mode != 2) {
      preferred = !preferred;
      if(cameras_[active_].subject == player_) {
        caption_frames = 2;
      }
    }
    return -1;
  }
  if(current().locked) {
    return -1;
  }
  if(key == 0x2f || key == 1 || key == 0x421) {
    if(key == 0x421) {
      if(!developer) {
        return -1;
      }
      follow_chosen = true;
      if(mode == 3) {
        mode = 1;
        current().mode = 0;
        return -1;
      }
      if(mode == 4) {
        return -1;
      }
    } else if(key == 0x2f) {
      follow_chosen = false;
    } else if(mode == 2) {
      return -1;
    }
    pending = mode == 2 ? 3 : 2;
    return mode == 2 ? 2 : 3;
  }
  bool squad = key == 0x31;
  if(squad ? mode != 3 : !developer || (key != 0x431 && key != 0x419)) {
    return -1;
  }
  auto at = std::ranges::find(subjects, viewed, &camera_subject::id);
  if(at == subjects.end()) {
    return -1;
  }
  auto start = at - subjects.begin();
  auto count = int(subjects.size());
  for(int i{1}; i <= count; ++i) {
    auto const &s{subjects[(start + count + (key == 0x419 ? -i : i)) % count]};
    if(s.height < (squad ? 0 : -99000) || (squad && s.group != find(player_, subjects).group)) {
      continue;
    }
    if(s.id == viewed) {
      return -1;
    }
    chosen = s.id;
    int queue{-1};
    if(mode == 2) {
      pending = 3;
      queue = 2;
    } else {
      select(chosen, subjects);
      caption_frames = 2;
    }
    if(!squad) {
      control = true;
    }
    return queue;
  }
  return -1;                                                                   // Guard a malformed list with no eligible objects.
}
auto view_chain::chase(unsigned frames)->int {
  if(frames <= 49) {
    return -1;
  }
  follow_chosen = false;
  pending = mode == 2 || mode == 3 ? 4 : 2;
  return mode == 3 ? -1 : mode == 2 ? 2 : 3;
}
void view_chain::apply(bool transition, std::span<camera_subject const> subjects) {
  if(transition) {
    if(pending != mode) {
      mode = pending;
      if(mode == 1) {
        if(!current().locked) {
          current().mode = 0;
        }
        control = preferred;
      } else {
        select(mode == 3 || (mode == 2 && follow_chosen) ? chosen : player_, subjects);
        if(!current().locked) {
          current().mode = mode == 3 ? 1 : mode == 4 ? 3 : 2;
        }
        if(mode != 3) {
          control = false;
        }
        if(mode >= 3) {
          caption_frames = 2;
        }
      }
    }
  } else if(mode == 3 && viewed == player_) {
    control = preferred;
  }
  if(caption_frames) {
    caption_subject = viewed;
    caption_control = control;
    --caption_frames;
  }
}
} // namespace earthsiege2
