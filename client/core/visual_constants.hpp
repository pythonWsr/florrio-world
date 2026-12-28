#pragma once

#include <cstdint>

namespace florr::client::core {

struct VisualType {
  std::uint8_t value{};
};

float visual_scale_30_or_10(VisualType type) noexcept;  // f7490
float visual_scale_50_or_25(VisualType type) noexcept;  // f7492
float visual_flag_71(VisualType type) noexcept;  // f7532
float visual_flag_72(VisualType type) noexcept;  // f7540
bool visual_is_72(VisualType type) noexcept;  // f7541
float visual_scale_30_or_15(VisualType type) noexcept;  // f7542
float visual_scale_150_or_60(VisualType type) noexcept;  // f7543
float visual_flag_74(VisualType type) noexcept;  // f7572
float visual_scale_15_or_25(VisualType type) noexcept;  // f7573
float visual_scale_10_or_20(VisualType type) noexcept;  // f7673

}  // namespace florr::client::core
