#pragma once
#include <vector>
#include "resources/model.h"

namespace fixture {

class model_fingerprint {
private:
  std::vector<uint8_t> values;

  template<typename T>
  void scalar(T value) {
    auto const word{static_cast<uint32_t>(value)};
    for(unsigned int i{0}; i < 4; ++i) values.push_back(static_cast<uint8_t>(word >> (i * 8)));
  }

  template<typename T, size_t N>
  void fields(std::array<T, N> const &data) {
    for(auto value : data) scalar(value);
  }

  template<typename T>
  void array(std::vector<T> const &data) {
    scalar(data.size());
    for(auto const &value : data) {
      if constexpr(std::is_integral_v<T>) {
        scalar(value);
      } else {
        fields(value);
      }
    }
  }

  void animation(earthsiege2::animation_list const &a) {
    scalar(a.sequences.size());
    for(auto const &s : a.sequences) {
      scalar(s.cyclic ? 0x1e0004 : 0x1e0001);
      scalar(s.tick);
      scalar(s.priority);
      scalar(s.ground_movement);
      scalar(s.frames.size());
      for(auto const &f : s.frames) {
        scalar(f.duration);
        scalar(f.transition_count);
        scalar(f.first_transition);
      }
      array(s.parts);
      array(s.pose_indices);
    }
    scalar(a.transitions.size());
    for(auto const &t : a.transitions) {
      scalar(t.tick);
      scalar(t.destination_sequence);
      scalar(t.destination_frame);
      scalar(t.ground_movement);
    }
    scalar(a.poses.size());
    for(auto const &p : a.poses) {
      fields(p.rotation);
      fields(p.translation);
    }
    array(a.defaults);
    scalar(a.relations.size());
    for(auto const &r : a.relations) {
      scalar(r.parent);
      scalar(r.node);
    }
  }

  void children(std::vector<earthsiege2::model_part> const &parts) {
    scalar(parts.size());
    for(auto const &p : parts) part(p);
  }

  void part(earthsiege2::model_part const &p) {
    scalar(p.kind);
    if(p.kind == earthsiege2::model_kind::null) return;
    scalar(p.header.transform);
    scalar(p.header.id);
    scalar(p.header.radius);
    fields(p.header.centre);
    std::visit([&](auto const &v){
      using T = std::remove_cvref_t<decltype(v)>;
      if constexpr(requires { v.children; }) children(v.children);
      if constexpr(std::is_same_v<T, earthsiege2::shape_part>) {
        array(v.cell_frame_counts);
        scalar(v.transforms.size());
        for(auto const &t : v.transforms) {
          fields(t.basis);
          scalar(t.type);
          scalar(t.flags);
          fields(t.translation);
        }
        scalar(v.animation ? 1 : 0);
        if(v.animation) animation(*v.animation);
        if(v.collision) {
          auto const &c{*v.collision};
          fields(c.size);
          fields(c.origin);
          scalar(c.cell_shift);
          fields(c.heights);
          array(c.cells);
        }
      } else if constexpr(std::is_same_v<T, earthsiege2::detail_part>) {
        array(v.distances);
      } else if constexpr(std::is_same_v<T, earthsiege2::cell_part>) {
        scalar(v.sequence);
      } else if constexpr(std::is_same_v<T, earthsiege2::billboard_part>) {
        scalar(v.bitmap);
        fields(v.offset);
      } else if constexpr(std::is_same_v<T, earthsiege2::bsp_part>) {
        scalar(v.nodes.size());
        for(auto const &n : v.nodes) {
          fields(n.normal);
          scalar(n.constant);
          scalar(n.front);
          scalar(n.back);
          scalar(n.transform);
        }
      } else if constexpr(std::is_same_v<T, earthsiege2::model_mesh>) {
        array(v.indices);
        array(v.points);
        scalar(v.materials.size() * 4);
        for(auto const &m : v.materials) {
          for(auto const &slot : {m.front_fill, m.front_line, m.back_fill, m.back_line}) {
            scalar(slot.value);
            scalar(slot.flags);
          }
        }
        scalar(v.polygons.size());
        for(auto const &f : v.polygons) {
          scalar(f.kind);
          scalar(f.normal);
          scalar(f.centre);
          scalar(f.vertex_count);
          scalar(f.vertex_list);
          scalar(f.material ? static_cast<int>(*f.material) * 4 : -1);
          scalar(f.normal_list ? static_cast<int>(*f.normal_list) : -1);
        }
        scalar(v.bsp.size());
        for(auto const &n : v.bsp) {
          scalar(n.constant);
          scalar(n.polygon);
          scalar(n.front);
          scalar(n.back);
        }
      }
    }, p.content);
  }

public:
  auto operator()(earthsiege2::model_resource const &model)->std::vector<uint8_t> {
    values.clear();
    children(model.roots);
    return std::move(values);
  }
};

} // namespace fixture
