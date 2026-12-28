#include "host/native_path_abi.hpp"
#include "render/native_path.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

using florr::client::render::NativePath;
using florr::client::render::NativePathView;
using florr::client::render::NativePoint;
using florr::client::render::flatten_path_quadratics;
using florr::client::render::stroke_path_round;

namespace {

static_assert(std::is_same_v<
              decltype(std::declval<NativePath&>().points),
              std::vector<NativePoint>>);
static_assert(std::is_same_v<
              decltype(std::declval<NativePath&>().verbs),
              std::vector<std::uint8_t>>);
static_assert(!std::is_copy_constructible_v<NativePath>);
static_assert(std::is_move_constructible_v<NativePath>);
static_assert(std::is_same_v<decltype(NativePathView{}.points),
                             std::span<const NativePoint>>);

void assert_path_shape(const NativePath& path) {
  std::size_t point_count = 0;
  std::size_t weight_count = 0;
  for (const auto verb : path.verbs) {
    switch (verb) {
      case 0:
      case 1:
        ++point_count;
        break;
      case 2:
      case 3:
        point_count += 2;
        if (verb == 3) ++weight_count;
        break;
      case 5:
        break;
      default:
        assert(false);
    }
  }
  assert(point_count == path.points.size());
  assert(weight_count == path.conic_weights.size());
}

void vector_lifecycle() {
  NativePath original;
  original.points.reserve(64);
  original.verbs.reserve(64);
  original.conic_weights.reserve(16);
  for (std::size_t index = 0; index < 40; ++index) {
    original.points.push_back({static_cast<float>(index), -static_cast<float>(index)});
    original.verbs.push_back(static_cast<std::uint8_t>(index & 1));
  }
  original.conic_weights.push_back(0.5f);
  const auto* point_storage = original.points.data();
  NativePath moved(std::move(original));
  assert(moved.points.data() == point_storage);
  assert(moved.points.size() == 40 && moved.verbs.size() == 40);
  assert(moved.conic_weights.size() == 1);

  NativePath assigned;
  assigned = std::move(moved);
  assert(assigned.points.data() == point_storage);
  assert(assigned.points.front().x == 0.0f);
  assert(assigned.points.back().y == -39.0f);
}

void stroke_and_flatten() {
  constexpr std::array points{NativePoint{0.0f, 0.0f}, NativePoint{40.0f, 0.0f},
                              NativePoint{40.0f, 40.0f}};
  constexpr std::array verbs{std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{1}};
  const NativePathView source{points, verbs};

  const auto copied = stroke_path_round(source, 0.0f);
  assert(copied.points.size() == points.size());
  assert(copied.verbs.size() == verbs.size());
  assert(copied.conic_weights.empty());
  assert(copied.points[2].x == 40.0f && copied.points[2].y == 40.0f);

  const auto stroked = stroke_path_round(source, 3.0f);
  assert(!stroked.points.empty());
  assert(!stroked.verbs.empty());
  assert(!stroked.conic_weights.empty());
  assert_path_shape(stroked);

  const auto flattened = flatten_path_quadratics(stroked);
  assert(flattened.conic_weights.empty());
  assert_path_shape(flattened);
  for (const auto verb : flattened.verbs) assert(verb != 3);

  constexpr std::array nonfinite_points{
      NativePoint{0.0f, 0.0f},
      NativePoint{std::numeric_limits<float>::infinity(), 0.0f}};
  constexpr std::array nonfinite_verbs{std::uint8_t{0}, std::uint8_t{1}};
  const auto rejected = stroke_path_round({nonfinite_points, nonfinite_verbs}, 3.0f);
  assert(rejected.points.empty() && rejected.verbs.empty());
}

void conic_flatten() {
  NativePath source;
  source.points = {{0.0f, 0.0f}, {10.0f, 5.0f}, {20.0f, 0.0f}};
  source.verbs = {0, 3};
  source.conic_weights = {0.5f};
  const auto flattened = flatten_path_quadratics(source);
  assert(flattened.conic_weights.empty());
  assert(flattened.verbs.size() == 3);
  assert(flattened.verbs[0] == 0 && flattened.verbs[1] == 2 &&
         flattened.verbs[2] == 2);
  assert_path_shape(flattened);
}

void abi_publication() {
  constexpr std::array points{NativePoint{0.0f, 0.0f}, NativePoint{40.0f, 0.0f}};
  constexpr std::array verbs{std::uint8_t{0}, std::uint8_t{1}};

  const auto* first = native_path_stroke_round(
      points.data(), points.size(), verbs.data(), verbs.size(), 3.0f);
  assert(first);
  assert(first[0] > 0 && first[1] > 0 && first[2] > 0);
  assert(first[3] != 0 && first[4] != 0 && first[5] != 0);
  const auto* first_points = reinterpret_cast<const NativePoint*>(
      static_cast<std::uintptr_t>(first[3]));
  assert(std::isfinite(first_points[0].x) && std::isfinite(first_points[0].y));

  const auto* copied = native_path_stroke_round(
      points.data(), points.size(), verbs.data(), verbs.size(), 0.0f);
  assert(copied == first);
  assert(copied[0] == points.size() && copied[1] == verbs.size() && copied[2] == 0);
  const auto* copied_points = reinterpret_cast<const NativePoint*>(
      static_cast<std::uintptr_t>(copied[3]));
  assert(copied_points[1].x == 40.0f && copied_points[1].y == 0.0f);

  const auto* flattened = native_path_stroke_round_flattened(
      points.data(), points.size(), verbs.data(), verbs.size(), 3.0f);
  assert(flattened == first);
  assert(flattened[0] > 0 && flattened[1] > 0 && flattened[2] == 0);
}

}  // namespace

int main() {
  vector_lifecycle();
  stroke_and_flatten();
  conic_flatten();
  abi_publication();
}
