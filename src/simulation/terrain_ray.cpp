// Terrain walk adapted from the MIT-licensed Herculan HeightGrid research.
#include <algorithm>
#include "simulation/fixed_math.h"
#include "terrain.h"
namespace earthsiege2 {
namespace {
auto add(int32_t a, int32_t b)->int32_t {
  return wrap_long(int64_t(a) + b);
}
auto sub(int32_t a, int32_t b)->int32_t {
  return wrap_long(int64_t(a) - b);
}
auto octant(int x, int y)->int {
  if(x < 0) {
    return y < 0 ? (x < y ? 4 : 5) : (-x < y ? 2 : 3);
  }
  if(y < 0) {
    return -x == y || -y < x ? 7 : 6;
  }
  return y < x ? 0 : 1;
}
auto scale(int value, int slope, bool truncate)->int32_t {
  return truncate ? wrap_long(int64_t(value) * slope) >> 16 : fixed_multiply(value, slope, 16);
}
auto plane(vec3<int16_t> const &n, int32_t constant, vec3<int32_t> const &a, vec3<int32_t> const &b)
->std::optional<vec3<int32_t>> {
  vec3<int32_t> run;
  for(size_t i{0}; i < 3; ++i) {
    run[i] = sub(b[i], a[i]);
  }
  int64_t d{0};
  int64_t v = constant;
  for(size_t i{0}; i < 3; ++i) {
    d += int64_t(n[i]) * run[i];
    v += int64_t(n[i]) * a[i];
  }
  auto denominator = wrap_long(d);
  auto numerator = wrap_long(-v);
  if(!denominator) {
    return {};
  }
  if(denominator < 0 ? (numerator > 0 || numerator < denominator)
                     : (numerator < 0 || denominator < numerator)) {
    return {};
  }
  vec3<int32_t> hit;
  for(size_t i{0}; i < 3; ++i) {
    hit[i] = add(wrap_long(int64_t(run[i]) * numerator / denominator), a[i]);
  }
  return hit;
}
class ray_walk {
  terrain const &g;
  int size;
  auto cell(int x, int y) const->terrain_cell const * {
    auto index = int64_t(y) * g.width() + x;
    auto cells = g.surface_data();
    return index < 0 || uint64_t(index) >= cells.size() ? nullptr : &cells[size_t(index)];
  }
  static auto blocks(vec3<int16_t> const &n, vec3<int16_t> const &dir)->bool {
    if(n[2] != 0x60e) {
      return n[2] < 0x60e;
    }
    return int64_t(n[0]) * dir[0] + int64_t(n[1]) * dir[1] + int64_t(n[2]) * dir[2] < -8000000;
  }
  auto blocks_at(int x, int y, vec3<int16_t> const &dir) const->bool {
    auto c = cell(x >> g.cell_shift(), y >> g.cell_shift());
    if(!c) {
      return true;
    }
    int fx = x & (size - 1);
    int fy = y & (size - 1);
    bool far = c->diagonal == 0 ? fx + fy > size : c->diagonal == 2 && fy <= fx;
    return blocks(far ? c->far_normal : c->near_normal, dir);
  }
  auto edge_blocks(int x, int y, int edge, vec3<int16_t> const &dir) const->int {
    auto here = cell(x, y);
    if(!here) {
      return 1;
    }
    bool near_far = edge == 1 || (edge >= 2 && ((here->diagonal == 0) == (edge == 2)));
    if(blocks(near_far ? here->far_normal : here->near_normal, dir)) {
      return 2;
    }
    auto there = cell(x + (edge == 0 ? -1 : edge == 1 ? 1 : 0), y + (edge == 2 ? 1 : edge == 3 ? -1 : 0));
    if(!there) {
      return 1;
    }
    bool far_far = edge == 0 || (edge >= 2 && ((there->diagonal == 0) == (edge == 3)));
    return blocks(far_far ? there->far_normal : there->near_normal, dir) ? 1 : 0;
  }
  auto diagonal(int x, int y, vec3<int32_t> const &a, vec3<int32_t> const &b) const->vec3<int32_t> {
    int ox = x * size;
    int oy = y * size;
    int ax = a[0] - ox;
    int ay = a[1] - oy;
    int bx = b[0] - ox;
    int by = b[1] - oy;
    bool anti = cell(x, y)->diagonal == 0;
    if(anti) {
      ax = size - ax;
      bx = size - bx;
    }
    bool near = ay < ax;
    if((by < bx) == near) {
      return a;
    }
    int mx{0};
    int my{0};
    for(int i{0}; i < 8; ++i) {
      mx = (ax + bx) >> 1;
      my = (ay + by) >> 1;
      if(mx == my) {
        break;
      }
      if((my < mx) == near) {
        ax = mx;
        ay = my;
      } else {
        bx = mx;
        by = my;
      }
    }
    if(anti) {
      mx = size - mx;
    }
    return {mx + ox, my + oy, 0};
  }
  auto below(int x, int y, vec3<int32_t> const &exit, int edge) const->bool {
    auto a = cell(x + (edge == 1), y + (edge == 2));
    auto b = cell(x + (edge != 0), y + (edge != 3));
    if(!a || !b) {
      return false;
    }
    int ah = a->height * g.height_scale();
    int bh = b->height * g.height_scale();
    if(std::min(ah, bh) >= exit[2]) {
      return true;
    }
    if(std::max(ah, bh) < exit[2]) {
      return false;
    }
    int along = edge < 2 ? exit[1] - y * size : exit[0] - x * size;
    return exit[2] <= add(ah, wrap_long(int64_t(along) * (bh - ah)) >> g.cell_shift());
  }
  auto surface(int x, int y, vec3<int32_t> a, vec3<int32_t> b) const->std::optional<vec3<int32_t>> {
    auto c = cell(x, y);
    if(!c) {
      return {};
    }
    int ox = x * size;
    int oy = y * size;
    a[0] = sub(a[0], ox);
    a[1] = sub(a[1], oy);
    b[0] = sub(b[0], ox);
    b[1] = sub(b[1], oy);
    auto constant = wrap_long(-int64_t(c->height) * g.height_scale() * c->near_normal[2]);
    auto hit = plane(c->near_normal, constant, a, b);
    if(hit &&
       (c->diagonal == 1 || (c->diagonal == 0 ? (*hit)[0] + (*hit)[1] <= size : (*hit)[0] < (*hit)[1]))) {
      (*hit)[0] = add((*hit)[0], ox);
      (*hit)[1] = add((*hit)[1], oy);
      return hit;
    }
    if(c->diagonal == 1) {
      return {};
    }
    if(c->diagonal == 0) {
      auto east = cell(x + 1, y);
      if(!east) {
        return {};
      }
      constant = wrap_long(-int64_t(east->height) * g.height_scale() * c->far_normal[2]);
      a[0] = sub(a[0], size);
      b[0] = sub(b[0], size);
      ox = add(ox, size);
    }
    // For diagonal 2 the retail far plane retains the near plane's constant.
    hit = plane(c->far_normal, constant, a, b);
    if(hit) {
      (*hit)[0] = add((*hit)[0], ox);
      (*hit)[1] = add((*hit)[1], oy);
    }
    return hit;
  }

public:
  auto standing_blocked(int32_t x, int32_t y) const->bool {
    return blocks_at(x, y, {});
  }
  explicit ray_walk(terrain const &ground)
    : g{ground},
      size{1 << ground.cell_shift()} {}
  auto run(vec3<int32_t> start, vec3<int32_t> end, bool volume) const->std::optional<vec3<int32_t>> {
    vec3<int32_t> delta;
    for(size_t i{0}; i < 3; ++i) {
      delta[i] = sub(end[i], start[i]);
    }
    while(std::ranges::any_of(delta, [](int x){return x > 32000 || x < -32000;})) {
      for(auto &x : delta) {
        x >>= 1;
      }
    }
    vec3<int16_t> dir{};
    if(volume) {
      auto v = delta;
      while(wrap_word(fast_distance(v)) >= 32001) {
        for(auto &x : v) {
          x >>= 1;
        }
      }
      auto magnitude = wrap_word(fast_distance(v));
      if(magnitude) {
        for(size_t i{0}; i < 3; ++i) {
          dir[i] = wrap_word(fixed_multiply(v[i], (2048 * 65536) / magnitude, 16));
        }
      }
    }
    auto divide{[](int a, int b){return b ? wrap_long(int64_t(a) * 65536 / b) : 65536;}};
    int syx = divide(delta[1], delta[0]), szx = divide(delta[2], delta[0]), sxy = divide(delta[0], delta[1]),
        szy = divide(delta[2], delta[1]);
    auto oct = octant(delta[0], delta[1]);
    bool major_x = oct == 0 || oct == 3 || oct == 4 || oct == 7;
    int sx = oct == 0 || oct == 1 || oct == 6 || oct == 7 ? 1 : -1;
    int sy = oct <= 3 ? 1 : -1;
    int ex = sx > 0 ? 1 : 0;
    int ey = sy > 0 ? 2 : 3;
    bool truncate_major = oct == 3;
    bool truncate_minor = oct == 2 || oct == 3;
    int cx = start[0] >> g.cell_shift();
    int cy = start[1] >> g.cell_shift();
    if(!g.valid(cx, cy)) {
      return {};
    }
    int bx = cx * size + (sx > 0 ? size : 0);
    int by = cy * size + (sy > 0 ? size : 0);
    int nx = cx;
    int ny = cy;
    auto cur = start;
    vec3<int32_t> exit{};
    vec3<int32_t> saved{};
    int carry{0};
    int carry_z{0};
    bool second{false};
    bool reached{false};
    bool first{true};
    bool last{false};
    do {
      if(!g.valid(cx, cy)) {
        return {};
      }
      int edge;
      if(second) {
        second = false;
        exit = saved;
        edge = major_x ? ex : ey;
        if(major_x) {
          nx += sx;
          bx += sx * size;
        } else {
          ny += sy;
          by += sy * size;
        }
      } else {
        if(major_x ? (sx > 0 ? bx < end[0] : end[0] < bx) : (sy > 0 ? by < end[1] : end[1] < by)) {
          if(first) {
            if(major_x) {
              int run = sub(bx, cur[0]);
              exit = {bx, add(scale(run, syx, truncate_major), cur[1]),
                      add(scale(run, szx, truncate_major), cur[2])};
              carry = sx * fixed_multiply(size, syx, 16);
              carry_z = sx * fixed_multiply(size, szx, 16);
            } else {
              int run = sub(by, cur[1]);
              exit = {add(scale(run, sxy, truncate_major), cur[0]), by,
                      add(scale(run, szy, truncate_major), cur[2])};
              carry = sy * fixed_multiply(size, sxy, 16);
              carry_z = sy * fixed_multiply(size, szy, 16);
            }
          } else if(major_x) {
            exit = {bx, add(cur[1], carry), add(cur[2], carry_z)};
          } else {
            exit = {add(cur[0], carry), by, add(cur[2], carry_z)};
          }
        } else {
          reached = true;
          exit = end;
        }
        bool minor_first =
            major_x ? (sy > 0 ? by < exit[1] : exit[1] < by) : (sx > 0 ? bx < exit[0] : exit[0] < bx);
        if(minor_first) {
          saved = exit;
          second = true;
          if(major_x) {
            int run = sub(by, cur[1]);
            exit = {add(scale(run, sxy, truncate_minor), cur[0]), by,
                    add(scale(run, szy, truncate_minor), cur[2])};
            edge = ey;
            ny += sy;
            by += sy * size;
          } else {
            int run = sub(bx, cur[0]);
            exit = {bx, add(scale(run, syx, truncate_minor), cur[1]),
                    add(scale(run, szx, truncate_minor), cur[2])};
            edge = ex;
            nx += sx;
            bx += sx * size;
          }
        } else if(major_x) {
          edge = ex;
          nx += sx;
          bx += sx * size;
        } else {
          edge = ey;
          ny += sy;
          by += sy * size;
        }
      }
      last = reached && !second;
      if(volume) {
        if(first && blocks_at(cur[0], cur[1], dir)) {
          return cur;
        }
        if(last) {
          if(!blocks_at(exit[0], exit[1], dir)) {
            return {};
          }
          return diagonal(cx, cy, cur, exit);
        }
        int blocked = edge_blocks(cx, cy, edge, dir);
        if(blocked) {
          return blocked == 2 ? diagonal(cx, cy, cur, exit) : exit;
        }
      } else if(!last) {
        if(below(cx, cy, exit, edge)) {
          if(auto hit = surface(cx, cy, cur, exit)) {
            return hit;
          }
        }
      } else {
        if(exit[2] <= g.height_at(exit[0], exit[1])) {
          return surface(cx, cy, cur, exit);
        }
        if(!first) {
          return {};
        }
        if(cur[2] <= g.height_at(cur[0], cur[1])) {
          return surface(cx, cy, cur, exit);
        }
      }
      if(!last) {
        cur = exit;
        cx = nx;
        cy = ny;
      }
      first = false;
    } while(!last);
    return {};
  }
};
} // anonymous namespace
auto terrain::blocks_movement_at(int32_t x, int32_t y) const->bool {
  return ray_walk{*this}.standing_blocked(x, y);
}
auto terrain::normal_at(int32_t x, int32_t y) const->std::optional<vec3<int16_t>> {
  int cx = x >> shift;
  int cy = y >> shift;
  if(!valid(cx, cy)) {
    return {};
  }
  auto const &c{cell(cx, cy)};
  int size = 1 << shift;
  int fx = x - cx * size;
  int fy = y - cy * size;
  return (c.diagonal == 2 ? fy < fx : size - fx < fy) ? c.far_normal : c.near_normal;
}
auto terrain::ray(vec3<int32_t> const &start, vec3<int32_t> const &end, bool slope_probe) const
->std::optional<vec3<int32_t>> {
  return ray_walk{*this}.run(start, end, slope_probe);
}
} // namespace earthsiege2
