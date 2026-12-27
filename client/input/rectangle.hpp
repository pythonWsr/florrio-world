#pragma once

#include <array>

namespace florr::client::input {

struct Point {
  float x;
  float y;
};

using Affine = std::array<float, 6>;
using Rectangle = std::array<Point, 4>;

Rectangle rectangle(const Affine& matrix, float x, float y, float width, float height) noexcept;
bool contains(const Rectangle& polygon, Point point) noexcept;

}  // namespace florr::client::input
