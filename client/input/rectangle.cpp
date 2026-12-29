#include "input/rectangle.hpp"

namespace florr::client::input {

Rectangle rectangle(const Affine& matrix, float x, float y, float width, float height) noexcept {
  Rectangle result{};
  const std::array<Point, 4> local{{{x, y}, {x + width, y}, {x + width, y + height},
                                  {x, y + height}}};
  for (unsigned index = 0; index < result.size(); ++index) {
    const auto point = local[index];
    result[index] = {matrix[0] * point.x + matrix[2] * point.y + matrix[4],
                     matrix[1] * point.x + matrix[3] * point.y + matrix[5]};
  }
  return result;
}

bool contains(const Rectangle& polygon, Point point) noexcept {
  bool positive = false;
  bool negative = false;
  for (unsigned index = 0; index < polygon.size(); ++index) {
    const auto first = polygon[index];
    const auto second = polygon[(index + 1) % polygon.size()];
    const float cross = (second.x - first.x) * (point.y - first.y) -
                        (second.y - first.y) * (point.x - first.x);
    if (cross != cross) return false;
    positive |= cross > 0.0f;
    negative |= cross < 0.0f;
    if (positive && negative) return false;
  }
  return positive || negative;
}

}  // namespace florr::client::input

#if !defined(CLIENT_CLEAN_BROWSER_RUNTIME)
extern "C" {
__attribute__((export_name("input_rectangle")))
void input_rectangle(florr::client::input::Rectangle* output,
                     const florr::client::input::Affine* matrix,
                     float x, float y, float width, float height) {
  *output = florr::client::input::rectangle(*matrix, x, y, width, height);
}
__attribute__((export_name("input_rectangle_hit")))
unsigned input_rectangle_hit(const florr::client::input::Rectangle* polygon, float x, float y) {
  return florr::client::input::contains(*polygon, {x, y}) ? 1 : 0;
}
}
#endif
