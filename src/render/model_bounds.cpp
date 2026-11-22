#include "model_bounds.h"
#include <cstdlib>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto model_visibility(vec3<int32_t> centre, int16_t radius,
                      camera_projection const &projection, rectangle const &bounds)->int {
  if(wrap_long(int64_t(centre[1]) + radius) <= projection.near_distance) return 0;
  auto width = bounds.left + projection.centre[0];
  if(width < 0) width = bounds.right - projection.centre[0];
  auto focal = int32_t{1} << projection.perspective_shift;
  auto cosine = model_cosine(direction_angle(focal, width));
  auto expanded = fixed_multiply(radius, (1 << 24) / cosine, 10);
  if(!centre[1]) centre[1] = 1;
  auto extent = wrap_long(int64_t(expanded) * focal + (centre[1] >> 1)) / centre[1];
  extent = std::abs(extent);
  auto const xy = project_point(centre, projection, projection_source::model);
  auto x = xy[0];
  auto y = xy[1];
  rectangle box{x - extent - 3, y - extent - 3, x + extent + 3, y + extent + 3};
  if(bounds.left > box.right || bounds.top > box.bottom || bounds.right < box.left || bounds.bottom < box.top) return 0;
  return bounds.left < box.left && bounds.top < box.top && bounds.right > box.right && bounds.bottom > box.bottom ? 2 : 1;
}
} // namespace earthsiege2
