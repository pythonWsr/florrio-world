#pragma once

#include <array>
#include <cstdint>

namespace florr::client::core {

struct AnimationTimeScaleTable {
  static constexpr std::array<float, 10> values{
      960000.0f, 480000.0f, 240000.0f, 120000.0f, 60000.0f,
      30000.0f,  10000.0f,  4000.0f,   2000.0f,  2000.0f};

  [[nodiscard]] constexpr float value(std::uint8_t index) const noexcept {
    return index < values.size() ? values[index] : 0.0f;
  }
};

inline constexpr AnimationTimeScaleTable kAnimationTimeScaleTable{};

}  // namespace florr::client::core
