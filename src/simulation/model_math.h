#pragma once
#include "resources/model.h"

namespace earthsiege2 {

auto model_cosine(int32_t angle)->int16_t;
auto direction_angle(int32_t x, int32_t y)->int16_t;
auto rotation_transform(vec3<int16_t> const &angles)->model_transform;
auto rotate_vector(vec3<int32_t> const &point, model_transform const &transform)->vec3<int32_t>;
auto transform_point(vec3<int32_t> const &point, model_transform const &transform)->vec3<int32_t>;
auto compose_transforms(model_transform const &local, model_transform const &parent)->model_transform;
auto inverse_transform(model_transform const &transform)->model_transform;
auto transform_angles(model_transform const &transform)->vec3<int16_t>;

} // namespace earthsiege2
