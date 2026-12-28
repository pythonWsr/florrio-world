#include "host/native_path_abi.hpp"

#include <array>
#include <cstdint>
#include <utility>

namespace {

using florr::client::render::NativePath;
using florr::client::render::NativePathView;
using florr::client::render::NativePoint;

NativePath published_path;
std::array<std::uint32_t, 6> result_view{};

// Keep the legacy six-word view at this host boundary; geometry code remains typed.
std::uint32_t address(const void* pointer) noexcept {
  return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pointer));
}

const std::uint32_t* publish_path(NativePath result) noexcept {
  published_path = std::move(result);
  result_view = {
      static_cast<std::uint32_t>(published_path.points.size()),
      static_cast<std::uint32_t>(published_path.verbs.size()),
      static_cast<std::uint32_t>(published_path.conic_weights.size()),
      address(published_path.points.data()),
      address(published_path.verbs.data()),
      address(published_path.conic_weights.data()),
  };
  return result_view.data();
}

}  // namespace

extern "C" __attribute__((export_name("native_path_stroke_round")))
const std::uint32_t* native_path_stroke_round(
    const NativePoint* points, std::uint32_t point_count,
    const std::uint8_t* verbs, std::uint32_t verb_count, float width) {
  return publish_path(florr::client::render::stroke_path_round(
      {{points, point_count}, {verbs, verb_count}}, width));
}

extern "C" __attribute__((export_name("native_path_stroke_round_flattened")))
const std::uint32_t* native_path_stroke_round_flattened(
    const NativePoint* points, std::uint32_t point_count,
    const std::uint8_t* verbs, std::uint32_t verb_count, float width) {
  const auto stroke = florr::client::render::stroke_path_round(
      {{points, point_count}, {verbs, verb_count}}, width);
  return publish_path(florr::client::render::flatten_path_quadratics(stroke));
}
