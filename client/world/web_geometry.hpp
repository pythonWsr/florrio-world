#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace florr::client::world {

struct WebPoint {
  float x;
  float y;
};

struct WebGeometry {
  std::uint32_t point_count;
  std::uint32_t operation_count;
  std::array<WebPoint, 161> points;
  std::array<std::uint8_t, 101> operations;
};

static_assert(offsetof(WebGeometry, points) == 8);
static_assert(offsetof(WebGeometry, operations) == 1296);

WebGeometry make_web_geometry() noexcept;

}  // namespace florr::client::world
