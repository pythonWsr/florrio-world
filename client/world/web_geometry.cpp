#include "world/web_geometry.hpp"

#include <cmath>

namespace florr::client::world {
namespace {

WebPoint radial_point(int index, float radius) noexcept {
  constexpr double full_turn = 0x1.921fb54442d18p+2;
  const float angle = static_cast<float>(static_cast<double>(index) * full_turn / 13.0);
  return {std::cos(angle) * radius, std::sin(angle) * radius};
}

}  // namespace

WebGeometry make_web_geometry() noexcept {
  WebGeometry geometry{};
  const auto point = [&geometry](WebPoint value) {
    geometry.points[geometry.point_count++] = value;
  };
  const auto operation = [&geometry](std::uint8_t value) {
    geometry.operations[geometry.operation_count++] = value;
  };
  for (int radius = 10; radius <= 50; radius += 10) {
    point({static_cast<float>(radius), 0.0f});
    operation(0);
    for (int segment = 0; segment < 13; ++segment) {
      const auto previous = radial_point(segment, static_cast<float>(radius));
      const auto next = radial_point(segment + 1, static_cast<float>(radius));
      const float sum_x = previous.x + next.x;
      const float sum_y = previous.y + next.y;
      const float length = static_cast<float>(std::sqrt(
          static_cast<double>(sum_x) * sum_x + static_cast<double>(sum_y) * sum_y));
      const float normal_x = length < 0x1p-23f ? 1.0f : sum_x / length;
      const float normal_y = length < 0x1p-23f ? 0.0f : sum_y / length;
      point({sum_x * 0.5f - normal_x * 5.0f, sum_y * 0.5f - normal_y * 5.0f});
      point(next);
      operation(2);
    }
    operation(5);
  }
  for (int spoke = 0; spoke < 13; ++spoke) {
    point({0.0f, 0.0f});
    operation(0);
    point(radial_point(spoke, 55.0f));
    operation(1);
  }
  return geometry;
}

}  // namespace florr::client::world

extern "C" __attribute__((export_name("web_geometry_build")))
const florr::client::world::WebGeometry* web_geometry_build() {
  static const auto geometry = florr::client::world::make_web_geometry();
  return &geometry;
}
