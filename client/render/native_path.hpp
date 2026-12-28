#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace florr::client::render {

struct NativePoint {
  float x;
  float y;
};

struct NativePath {
  NativePath() = default;
  NativePath(const NativePath&) = delete;
  NativePath& operator=(const NativePath&) = delete;
  NativePath(NativePath&&) noexcept = default;
  NativePath& operator=(NativePath&&) noexcept = default;

  std::vector<NativePoint> points;
  std::vector<std::uint8_t> verbs;
  std::vector<float> conic_weights;
};

struct NativePathView {
  std::span<const NativePoint> points;
  std::span<const std::uint8_t> verbs;
};

NativePath stroke_path_round(NativePathView source, float width) noexcept;
NativePath flatten_path_quadratics(const NativePath& source) noexcept;

}  // namespace florr::client::render
