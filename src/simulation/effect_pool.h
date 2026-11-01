#pragma once
#include <array>
#include <optional>
#include <vector>
namespace earthsiege2 {
// Stable slots, oldest-first traversal and deletion deferred until the draw phase.
template <class T, size_t Capacity> class effect_pool {
  struct node {
    T value{};
    std::optional<size_t> previous, next;
    bool pending{};
  };
  std::array<std::optional<node>, Capacity> slots;
  std::vector<size_t> free;
  std::optional<size_t> first, last;

public:
  effect_pool() {
    for(size_t i = Capacity; i; --i)
      free.push_back(i - 1);
  }
  auto available() const -> bool {
    return !free.empty();
  }
  auto size() const -> size_t {
    return Capacity - free.size();
  }
  auto oldest() const -> std::optional<size_t> {
    return first;
  }
  auto newer(size_t id) const -> std::optional<size_t> {
    return slots.at(id)->next;
  }
  auto get(size_t id) -> T & {
    return slots.at(id)->value;
  }
  auto get(size_t id) const -> T const & {
    return slots.at(id)->value;
  }
  auto pending(size_t id) const -> bool {
    return slots.at(id)->pending;
  }
  void defer(size_t id) {
    slots.at(id)->pending = true;
  }
  auto allocate() -> std::optional<size_t> {
    if(free.empty())
      return {};
    auto id = free.back();
    free.pop_back();
    slots[id] = node{{}, last, {}, false};
    if(last)
      slots[*last]->next = id;
    else
      first = id;
    last = id;
    return id;
  }
  void replace(size_t id) {
    slots.at(id)->value = T{};
    slots[id]->pending = false;
  }
  void release(size_t id) {
    auto const &n = slots.at(id).value();
    if(n.previous)
      slots[*n.previous]->next = n.next;
    else
      first = n.next;
    if(n.next)
      slots[*n.next]->previous = n.previous;
    else
      last = n.previous;
    slots[id].reset();
    free.push_back(id);
  }
  template <class F> void flush(F const &destroy) {
    for(auto id = first; id;) {
      auto next = newer(*id);
      if(pending(*id)) {
        destroy(get(*id));
        release(*id);
      }
      id = next;
    }
  }
  void flush() {
    flush([](T const &) {});
  }
};
} // namespace earthsiege2
