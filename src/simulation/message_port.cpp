#include "message_port.h"
#include <algorithm>
namespace earthsiege2 {
void message_port::post(int subject, std::string text, std::span<uint8_t const> a, uint32_t now) {
  auto attr = [&](size_t i)->uint8_t { return i < a.size() ? a[i] : 0; };
  queued_message entry{attr(0),
                       subject,
                       attr(1),
                       attr(2),
                       attr(7),
                       std::move(text),
                       uint32_t(attr(3)) * 60,
                       uint32_t(attr(4)) * 60,
                       now + uint32_t(attr(5)) * 60,
                       now + uint32_t(attr(6)) * 60};
  entry.token = ++serial_;
  if(queue_.size() == 10) {
    auto last = std::prev(queue_.end());
    if(&*last == current_) {
      --last;
    }
    queue_.erase(last);
  }
  auto at =
      std::find_if(queue_.begin(), queue_.end(), [&](auto const &v){ return entry.priority < v.priority; });
  queue_.insert(at, std::move(entry));
}
auto message_port::withdraw(int id, int subject)->bool {
  if(current_ && current_->id == id && current_->subject == subject) {
    if(due) {
      return false;
    }
    cancelled = true;
    return true;
  }
  auto at = std::find_if(queue_.begin(), queue_.end(),
                         [&](auto const &v){ return v.id == id && v.subject == subject; });
  if(at == queue_.end()) {
    return false;
  }
  queue_.erase(at);
  return true;
}
void message_port::pop() {
  auto at = std::find_if(queue_.begin(), queue_.end(), [&](auto const &v){ return &v == current_; });
  if(at != queue_.end()) {
    queue_.erase(at);
  }
  current_ = nullptr;
  cancelled = ready = false;
}
void message_port::tick(uint32_t now, bool disabled) {
  if(!queue_.empty()) {
    for(auto it = std::next(queue_.begin()); it != queue_.end();) {
      if(it->max_wait < now && &*it != current_) {
        it = queue_.erase(it);
      } else {
        ++it;
    }
      }
  }
  if(!current_ && !queue_.empty()) {
    current_ = &queue_.front();
  }
  if(!current_) {
    return;
  }
  if(!ready && !cancelled) {
    if(current_->max_wait < now) {
      pop();
      shown = suppressed = false;
    } else if(current_->min_wait < now && !due) {
      due = true;
      ready = false;
      if(begin) {
        begin(*current_);
      }
    }
  } else if(!due || cancelled) {
    if(cancelled || (shown && current_->max_time < now) ||
       (shown && current_->min_time < now && queue_.size() > 1) || disabled) {
      if(!erase || erase()) {
        pop();
        due = false;
      }
    }
  } else if(show && show(*current_)) {
    current_->min_time += now;
    current_->max_time += now;
    due = false;
  }
}
computer_messages::computer_messages() {
  port.show = [this](auto const &message){ return show(message); };
  port.erase = [this]{ return erase(); };
}
auto computer_messages::show(queued_message const &m)->bool {
  if(disabled) {
    return false;
  }
  if(mode != 1 && !external) {
    if(m.id == last_id && now_ < last_at + 300) {
      port.shown = false;
      port.cancelled = true;
      last_at = now_;
      return false;
    }
    last_at = now_;
    last_id = m.id;
    text = m.text.substr(0, 80);
    shown_at = now_;
    scroll_x = right;
    port.shown = true;
    port.suppressed = false;
    int sound = m.id == 0 || m.id == 19                                              ? 25
                : m.id == 12 || m.id == 15 || m.id == 16 || m.id == 20 || m.id == 21 ? 24
                                                                                     : 26;
    if(tone) {
      tone(sound);
    }
    if(m.id == 54) {
      blink = true;
    }
  } else {
    port.shown = true;
    port.suppressed = true;
  }
  if(mode != 0 && speak) {
    speak(m.clip);
  }
  return true;
}
auto computer_messages::erase()->bool {
  // The native erase leaves the flags alone when the line was suppressed.
  if(port.shown && !port.suppressed) {
    port.shown = port.suppressed = false;
    erased = true;
    blink = false;
  }
  return true;
}
void computer_messages::update(uint32_t now) {
  erased = false;
  now_ = now;
  scroll_x = right - int(uint32_t(70 * (now - shown_at)) / 60);
  if(port.due) {
    port.ready = true;
  }
  port.tick(now, disabled);
}
} // namespace earthsiege2
