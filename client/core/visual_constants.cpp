#include "core/visual_constants.hpp"

namespace florr::client::core {

float visual_scale_30_or_10(VisualType type) noexcept {
  return type.value == 59 || type.value == 60 ? 30.0f : 10.0f;
}

float visual_scale_50_or_25(VisualType type) noexcept {
  return type.value == 59 || type.value == 60 ? 50.0f : 25.0f;
}

float visual_flag_71(VisualType type) noexcept {
  return type.value == 71 ? 2.0f : 0.0f;
}

float visual_flag_72(VisualType type) noexcept {
  return visual_is_72(type) ? 2.0f : 0.0f;
}

bool visual_is_72(VisualType type) noexcept {
  return type.value == 72;
}

float visual_scale_30_or_15(VisualType type) noexcept {
  return visual_is_72(type) ? 30.0f : 15.0f;
}

float visual_scale_150_or_60(VisualType type) noexcept {
  return type.value == 58 ? 150.0f : 60.0f;
}

float visual_flag_74(VisualType type) noexcept {
  return type.value == 74 ? 2.0f : 0.0f;
}

float visual_scale_15_or_25(VisualType type) noexcept {
  return type.value == 74 ? 15.0f : 25.0f;
}

float visual_scale_10_or_20(VisualType type) noexcept {
  switch (type.value) {
    case 23:
    case 37:
    case 38:
    case 39:
      return 20.0f;
    default:
      return 10.0f;
  }
}

}  // namespace florr::client::core
